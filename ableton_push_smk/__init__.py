# Ableton Push Custom Script for SMK-37 Controller
# Implements scene triggering, groove box control, and velocity-based feedback
# Compatible with Ableton Live 11+

from __future__ import absolute_import, print_function, unicode_literals

import Live
from _Framework.ControlSurface import ControlSurface
from _Framework.Layer import Layer
from _Framework.DeviceComponent import DeviceComponent
from _Framework.MixerComponent import MixerComponent
from _Framework.SliderElement import SliderElement
from _Framework.TransportComponent import TransportComponent
from _Framework.InputControlElement import MIDI_CC_TYPE, MIDI_NOTE_TYPE
from _Framework.ButtonElement import ButtonElement
from _Framework.ButtonMatrixElement import ButtonMatrixElement
from _Framework.SessionComponent import SessionComponent
from _Framework.EncoderElement import EncoderElement
from Launchpad.ConfigurableButtonElement import ConfigurableButtonElement

import time
from itertools import chain

class AbletonPushSMK(ControlSurface):
    """
    Custom Ableton Push emulation for SMK-37 controller

    **IMPORTANT:** Configure with ARBI MIDI (Port 2) in Ableton preferences

    Pad Layout:
    - Pads 1-4: Scene 1 clip triggers (CC 40-43)
    - Pads 9-12: Scene 2 clip triggers (CC 48-51)
    - Pad 5: Scene 1 enable/disable (CC 44)
    - Pad 13: Scene 2 enable/disable (CC 52)
    - Pad 6: Arm Track (CC 45)
    - Pad 7: Stop All Tracks (CC 46)
    - Pad 8: Scene Box select up (CC 47)
    - Pad 16: Scene Box select down (CC 55)
    - Pad 14: Play/Stop (CC 53)
    - Pad 15: Record (CC 54)

    Knob/Button Functions:
    - Arrow <>: Track select (CC 65-66)
    - Oct-/Oct+: Track box selector left/right (CC 67-69)
    - PATCH: Return to zero (CC 70)
    - PARA: Rewind (CC 71)
    - FX: Forward (CC 72)
    - SEQ: Stop (CC 73)
    - SEQ PLAY: Play/Stop (CC 74)
    - SEQ REC: Record (CC 75)

    Configuration:
    - MIDI Channel: 9 (Channel 9 in Ableton)
    - MIDI Port: ARBI MIDI (Port 2)
    - Firmware: SMK-37 with ARBI MIDI firmware v1.0+
    """

    def __init__(self, c_instance):
        super(AbletonPushSMK, self).__init__(c_instance)

        with self.component_guard():
            # Initialize settings
            self._settings()

            # Initialize MIDI controls
            self._init_midi_inputs()

            # Initialize mixer and session
            self._init_mixer()

            # Initialize transport and session box
            self._init_transport()

            # Store track/scene offsets
            self.current_track_offset = 0
            self.current_scene_offset = 0

            # Feedback configuration
            self._setup_feedback_values()

            # Build session control
            self._build_session_control()

            # Add listeners
            self.song().add_tracks_listener(self._on_tracks_changed)
            self.song().add_scenes_listener(self._on_scenes_changed)

    def _settings(self):
        """Configure global settings"""
        self.global_feedback = "custom"
        self.global_feedback_active = True
        self.global_LED_on = 127
        self.global_LED_off = 0
        self.controller_LED_on = 127
        self.controller_LED_off = 0

    def _init_midi_inputs(self):
        """Initialize MIDI input controls for SMK pads and buttons"""
        self.pads = {}
        self.knobs = {}
        self.buttons = {}

        # Scene 1 clip triggers (Pads 1-4, CC 40-43)
        for i in range(4):
            pad = ConfigurableButtonElement(
                True, MIDI_CC_TYPE, 9, 40 + i
            )
            pad.set_on_off_values(self.global_LED_on, self.global_LED_off)
            self.pads[f"scene1_clip_{i}"] = pad

        # Scene 2 clip triggers (Pads 9-12, CC 48-51)
        for i in range(4):
            pad = ConfigurableButtonElement(
                True, MIDI_CC_TYPE, 9, 48 + i
            )
            pad.set_on_off_values(self.global_LED_on, self.global_LED_off)
            self.pads[f"scene2_clip_{i}"] = pad

        # Scene enable/disable
        self.pads["scene1_enable"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 44
        )
        self.pads["scene1_enable"].set_on_off_values(
            self.global_LED_on, self.global_LED_off
        )

        self.pads["scene2_enable"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 52
        )
        self.pads["scene2_enable"].set_on_off_values(
            self.global_LED_on, self.global_LED_off
        )

        # Control pads
        self.pads["arm_track"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 45
        )
        self.pads["arm_track"].set_on_off_values(
            self.global_LED_on, self.global_LED_off
        )

        self.pads["stop_all"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 46
        )
        self.pads["stop_all"].set_on_off_values(
            self.global_LED_on, self.global_LED_off
        )

        self.pads["scene_up"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 47
        )
        self.pads["scene_down"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 55
        )

        self.pads["play_stop"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 53
        )
        self.pads["play_stop"].set_on_off_values(
            self.global_LED_on, self.global_LED_off
        )

        self.pads["record"] = ConfigurableButtonElement(
            True, MIDI_CC_TYPE, 9, 54
        )
        self.pads["record"].set_on_off_values(
            self.global_LED_on, self.global_LED_off
        )

        # Knobs/encoders
        self.knobs["track_left"] = EncoderElement(
            MIDI_CC_TYPE, 9, 65, Live.MidiMap.MapMode.absolute
        )
        self.knobs["track_right"] = EncoderElement(
            MIDI_CC_TYPE, 9, 66, Live.MidiMap.MapMode.absolute
        )

        # Transport buttons
        self.buttons["return_zero"] = ButtonElement(
            True, MIDI_CC_TYPE, 9, 70
        )
        self.buttons["rewind"] = ButtonElement(
            True, MIDI_CC_TYPE, 9, 71
        )
        self.buttons["forward"] = ButtonElement(
            True, MIDI_CC_TYPE, 9, 72
        )
        self.buttons["stop"] = ButtonElement(
            True, MIDI_CC_TYPE, 9, 73
        )
        self.buttons["play"] = ButtonElement(
            True, MIDI_CC_TYPE, 9, 74
        )
        self.buttons["rec"] = ButtonElement(
            True, MIDI_CC_TYPE, 9, 75
        )

    def _init_mixer(self):
        """Initialize mixer component"""
        num_tracks = 8
        num_returns = 4
        self.mixer = MixerComponent(num_tracks, num_returns)

    def _init_transport(self):
        """Initialize transport component"""
        self.transport = TransportComponent()

        # Map transport controls
        self.transport.set_stop_button(self.buttons.get("stop"))
        self.transport.set_play_button(self.buttons.get("play"))

    def _setup_feedback_values(self):
        """Setup feedback LED values for different states"""
        self.feedback_values = {
            "Scene": 20,  # Scene available
            "NoScene": 0,  # No scene
            "SceneTriggered": 127,  # Scene triggered/playing
            "ClipStarted": 127,  # Clip playing
            "ClipStopped": 0,  # Clip stopped
            "ClipRecording": 127,  # Clip recording
            "ClipTriggeredPlay": 100,  # Clip triggered to play
            "ClipTriggeredRecord": 100,  # Clip triggered to record
            "RecordButton": 127,  # Record enabled
            "StopClip": 50,  # Stop clip indicator
            "StopClipTriggered": 127,  # Stop clip triggered
            "StopTrackPlaying": 127,  # Stop track when playing
            "StopTrackStopped": 0,  # Stop track when stopped
            "StopAllOn": 127,  # Stop all clips on
            "StopAllOff": 0,  # Stop all clips off
        }

    def _build_session_control(self):
        """Build session control with clip launching"""
        num_tracks = 4
        num_scenes = 2

        # Scene 1 clips (Pads 1-4)
        scene1_clips = [
            self.pads[f"scene1_clip_{i}"] for i in range(4)
        ]

        # Scene 2 clips (Pads 9-12)
        scene2_clips = [
            self.pads[f"scene2_clip_{i}"] for i in range(4)
        ]

        # Combine into grid (2 rows x 4 columns)
        all_clips = [scene1_clips, scene2_clips]

        # Scene launch buttons (Pads 5 and 13)
        scene_launch = [
            self.pads["scene1_enable"],
            self.pads["scene2_enable"],
        ]

        # Create session component
        self._session = SessionComponent(num_tracks, num_scenes)
        self._session.set_offsets(0, 0)

        # Set clip launch grid
        clip_grid = ButtonMatrixElement(rows=all_clips)
        self._session.set_clip_launch_buttons(clip_grid)

        # Set scene launch buttons
        scene_launch_grid = ButtonMatrixElement(rows=[scene_launch])
        self._session.set_scene_launch_buttons(scene_launch_grid)

        # Set stop all clips button
        self._session.set_stop_all_clips_button(self.pads["stop_all"])

        # Configure feedback for scenes and clips
        for scene_index in range(num_scenes):
            scene = self._session.scene(scene_index)
            scene.set_scene_value(self.feedback_values["Scene"])
            scene.set_no_scene_value(self.feedback_values["NoScene"])
            scene.set_triggered_value(self.feedback_values["SceneTriggered"])

            for track_index in range(num_tracks):
                clip_slot = scene.clip_slot(track_index)
                clip_slot.set_triggered_to_play_value(
                    self.feedback_values["ClipTriggeredPlay"]
                )
                clip_slot.set_triggered_to_record_value(
                    self.feedback_values["ClipTriggeredRecord"]
                )
                clip_slot.set_started_value(
                    self.feedback_values["ClipStarted"]
                )
                clip_slot.set_stopped_value(
                    self.feedback_values["ClipStopped"]
                )
                clip_slot.set_recording_value(
                    self.feedback_values["ClipRecording"]
                )

        # Set highlighting session
        self.set_highlighting_session_component(self._session)

        # Refresh state
        self.refresh_state()

    def _on_tracks_changed(self):
        """Handle track changes"""
        self.log("Tracks changed")

    def _on_scenes_changed(self):
        """Handle scene changes"""
        self.log("Scenes changed")

    def disconnect(self):
        """Disconnect control surface"""
        super(AbletonPushSMK, self).disconnect()

def create_instance(c_instance):
    return AbletonPushSMK(c_instance)
