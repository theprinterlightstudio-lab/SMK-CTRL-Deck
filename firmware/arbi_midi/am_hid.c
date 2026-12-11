/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the HID mouse's endpoint (EP2 IN interrupt), after the generated USB file (its SIE access, sie_wr /
 * sie_rd, and usb_poll's TIMER5 context, the only place SIE registers are touched). Descriptors and the report
 * ring: am_hid.h. EP2 and EP3 are free here: ARBI MIDI has no CDC console (FELUCCA_CDC 0), the one that used them in
 * Felucca. EP2 IN: the mouse; EP3 IN + OUT: the vendor link to the PC helper. */

static uint8_t am_hid_buf[8] __attribute__((aligned(4)));
static uint8_t am_vh_tx[AM_VH_N] __attribute__((aligned(4)));
static uint8_t am_vh_rx[AM_VH_N + 4] __attribute__((aligned(4)));
static uint8_t am_vh_pend;                              /* an EP3 OUT report seen, not taken yet (the ring was full) */

static void am_hid_ep_config(void)                      /* SET_CONFIGURATION 1 (ep1_config) */
{
    fm1_usb_ep_txbuf(AM_HID_EP, am_hid_buf);
    sie_wr(S_INDEX, AM_HID_EP);
    sie_wr(S_TXMAXP, 0xFF);                             /* (as EP1) */
    sie_wr(S_TXCSR1, 0x48);                             /* ClrDataTog + FlushFIFO */
    sie_wr(S_TXCSR2, 0);
    fm1_usb_ep_txbuf(AM_VH_EP, am_vh_tx);                /* EP3 IN + OUT: the helper link (as Felucca's CDC EP3) */
    fm1_usb_ep_rxbuf(AM_VH_EP, am_vh_rx);
    sie_wr(S_INDEX, AM_VH_EP);
    sie_wr(S_TXMAXP, 0xFF);
    sie_wr(S_TXCSR1, 0x48);
    sie_wr(S_TXCSR2, 0);
    sie_wr(S_RXMAXP, 0xFF);
    sie_wr(S_RXCSR1, 0x90);                             /* ClrDataTog + FlushFIFO */
    sie_wr(S_RXCSR2, 0);
    sie_wr(S_INTRRX1E, 0x0A);                           /* EP1 + EP3 OUT */
    fm1_usb_ep_enable((1u << AM_HID_EP) | (1u << AM_VH_EP));
    am_vh_pend = 1;                                     /* look once: a report may already wait */
}

static void am_hid_reset(void)                          /* bus reset: nothing stale for the next host */
{
    am_hq_r = am_hq_w;
    am_vq_r = am_vq_w;
    am_vh_pend = 0;
}

/* one report, when the last one has gone (TxPktRdy clear). Report protocol: the ID + its bytes (mouse 6, keys 2);
 * boot protocol: the mouse's first 3 bytes, no ID, and the volume keys dropped (a boot mouse has none) */
static void am_hid_tx_mouse(void)
{
    uint32_t csr, i, n;
    const uint8_t *q;
    if (am_hq_r == am_hq_w)
        return;
    sie_wr(S_INDEX, AM_HID_EP);
    csr = sie_rd(S_TXCSR1);
    if (csr & 0x01u)
        return;                                         /* previous report still pending */
    if (csr & 0x80u)
        sie_wr(S_TXCSR1, csr & ~0x80u);
    __asm__ volatile("" ::: "memory");
    q = am_hq[am_hq_r % AM_HQ];
    if (!am_hid_proto && q[0] != 1u) {
        am_hq_r++;
        return;
    }
    n = !am_hid_proto ? 3u : am_hid_len(q[0]);
    for (i = 0; i < n; i++)
        am_hid_buf[i] = q[i + (am_hid_proto ? 0u : 1u)];
    __asm__ volatile("" ::: "memory");
    am_hq_r++;
    fm1_usb_ep_send(AM_HID_EP, am_hid_buf, n);
    sie_wr(S_TXCSR1, sie_rd(S_TXCSR1) | 0x01u);
    am_hid_sent++;
}

/* EP3 OUT: a report from the helper into the ring (left waiting, NAKed, while the ring is full) */
static void am_vh_rx_take(void)
{
    uint32_t csr, n, i;
    uint8_t *q;
    sie_wr(S_INDEX, AM_VH_EP);
    csr = sie_rd(S_RXCSR1) | (sie_rd(S_RXCSR2) << 8);
    if (!(csr & 1u)) {
        am_vh_pend = 0;
        return;
    }
    if (am_vr_w - am_vr_r >= AM_VR)
        return;                                         /* am_vh_pend stays: retried next poll */
    am_vh_pend = 0;
    n = sie_rd(S_RXCOUNT1) | (sie_rd(S_RXCOUNT2) << 8);
    if (n > AM_VH_N)
        n = AM_VH_N;
    fm1_usb_rx_sync();
    q = am_vr[am_vr_w % AM_VR];
    for (i = 0; i < AM_VH_N; i++)
        q[i] = i < n ? am_vh_rx[i] : 0u;
    __asm__ volatile("" ::: "memory");
    am_vr_w++;
    am_vh_got++;
    csr = (csr & ~0x164u) | 0x10u;                      /* (as usb.c's ep3_rx) RxPktRdy cleared */
    sie_wr(S_RXCSR1, csr & 0xFFu);
    sie_wr(S_RXCSR2, csr >> 8);
}

/* EP3 IN: one report to the helper when the last one has gone */
static void am_vh_tx_one(void)
{
    uint32_t csr, i;
    const uint8_t *q;
    if (am_vq_r == am_vq_w)
        return;
    sie_wr(S_INDEX, AM_VH_EP);
    csr = sie_rd(S_TXCSR1);
    if (csr & 0x01u)
        return;
    if (csr & 0x80u)
        sie_wr(S_TXCSR1, csr & ~0x80u);
    __asm__ volatile("" ::: "memory");
    q = am_vq[am_vq_r % AM_VQ];
    for (i = 0; i < AM_VH_N; i++)
        am_vh_tx[i] = q[i];
    __asm__ volatile("" ::: "memory");
    am_vq_r++;
    fm1_usb_ep_send(AM_VH_EP, am_vh_tx, AM_VH_N);
    sie_wr(S_TXCSR1, sie_rd(S_TXCSR1) | 0x01u);
    am_vh_sent++;
}

/* usb_poll (configured): the mouse report, the helper link both ways; ir: usb_poll's INTRRX1 read */
static void am_hid_tx(uint32_t ir)
{
    am_hid_tx_mouse();
    if (ir & (1u << AM_VH_EP))
        am_vh_pend = 1;
    if (am_vh_pend)
        am_vh_rx_take();
    am_vh_tx_one();
}
