# SMK-37 Ableton Push Custom Script
# Direct MIDI implementation for scene triggering and groove box control
# MIDI Channel: 9 (Channel 9 in Ableton)
# MIDI Port: ARBI MIDI (Port 2)

from __future__ import absolute_import, print_function, unicode_literals

import Live
from _Framework.ControlSurface import ControlSurface
from _Framework.ButtonElement import ButtonElement
from _Framework.ButtonMatrixElement import ButtonMatrixElement
from _Framework.SessionComponent import SessionComponent
from _Framework.TransportComponent import TransportComponent
from _Framework.MixerComponent import MixerComponent
from _Framework.InputControlElement import MIDI_CC_TYPE
from Launchpad.ConfigurableButtonElement import ConfigurableButtonElement


class SMK_AbletonPush(ControlSurface):
    """
    SMK-37 Ableton Push Emulation

    Use ARBI MIDI (Port 2) for MIDI input/output

    Pad Layout:
    - Pads 1-4 (CC 40-43):   Scene 1 clip triggers
    - Pads 9-12 (CC 48-51):  Scene 2 clip triggers
    - Pad 5 (CC 44):         Scene 1 launch
    - Pad 13 (CC 52):        Scene 2 launch
    - Pad 6 (CC 45):         Arm track
    - Pad 7 (CC 46):         Stop all clips
    - Pad 8 (CC 47):         Scene up
    - Pad 16 (CC 55):        Scene down
    - Pad 14 (CC 53):        Play/Stop
    - Pad 15 (CC 54):        Record
    """

    def __init__(self, c_instance):
        super(SMK_AbletonPush, self).__init__(c_instance)

        with self.component_guard():
            self.log_message("SMK Ableton Push: Initializing...")

            # Create MIDI controls
            self._create_controls()

            # Create session component
            self._create_session()

            # Create transport
            self._create_transport()

            # Create mixer
            self._create_mixer()

            self.log_message("SMK Ableton Push: Ready!")

    def _create_controls(self):
        """Create all MIDI control elements"""

        # Scene 1 clip triggers (Pads 1-4, CC 40-43)
        self.scene1_clips = []
        for i in range(4):
            pad = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 40 + i)
            pad.set_on_off_values(127, 0)
            self.scene1_clips.append(pad)

        # Scene 2 clip triggers (Pads 9-12, CC 48-51)
        self.scene2_clips = []
        for i in range(4):
            pad = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 48 + i)
            pad.set_on_off_values(127, 0)
            self.scene2_clips.append(pad)

        # Scene launch buttons
        self.scene1_launch = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 44)
        self.scene1_launch.set_on_off_values(127, 0)

        self.scene2_launch = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 52)
        self.scene2_launch.set_on_off_values(127, 0)

        # Control buttons
        self.arm_track = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 45)
        self.arm_track.set_on_off_values(127, 0)

        self.stop_all = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 46)
        self.stop_all.set_on_off_values(127, 0)

        self.scene_up = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 47)
        self.scene_down = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 55)

        self.play_stop = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 53)
        self.play_stop.set_on_off_values(127, 0)

        self.record = ConfigurableButtonElement(True, MIDI_CC_TYPE, 9, 54)
        self.record.set_on_off_values(127, 0)

        # Transport buttons
        self.return_zero = ButtonElement(True, MIDI_CC_TYPE, 9, 70)
        self.rewind = ButtonElement(True, MIDI_CC_TYPE, 9, 71)
        self.forward = ButtonElement(True, MIDI_CC_TYPE, 9, 72)
        self.stop = ButtonElement(True, MIDI_CC_TYPE, 9, 73)
        self.play = ButtonElement(True, MIDI_CC_TYPE, 9, 74)
        self.rec = ButtonElement(True, MIDI_CC_TYPE, 9, 75)

    def _create_session(self):
        """Create session component for clip launching"""

        # Create session (2 scenes x 4 tracks)
        self._session = SessionComponent(4, 2)
        self._session.set_offsets(0, 0)

        # Build clip grid
        clip_grid = ButtonMatrixElement(rows=[
            self.scene1_clips,
            self.scene2_clips
        ])
        self._session.set_clip_launch_buttons(clip_grid)

        # Set scene launch buttons
        scene_buttons = ButtonMatrixElement(rows=[[
            self.scene1_launch,
            self.scene2_launch
        ]])
        self._session.set_scene_launch_buttons(scene_buttons)

        # Set stop all clips button
        self._session.set_stop_all_clips_button(self.stop_all)

        # Configure LED feedback values
        feedback_config = {
            "Scene": 20,                   # Dim green = scene available
            "NoScene": 0,                  # Off
            "SceneTriggered": 127,         # Bright = scene playing
            "ClipStarted": 127,            # Bright green = clip playing
            "ClipStopped": 0,              # Off
            "ClipRecording": 127,          # Bright = recording
            "ClipTriggeredPlay": 100,      # Medium = queued to play
            "ClipTriggeredRecord": 100,    # Medium = queued to record
            "RecordButton": 127,
            "StopClip": 50,
            "StopClipTriggered": 127,
            "StopTrackPlaying": 127,
            "StopTrackStopped": 0,
            "StopAllOn": 127,
            "StopAllOff": 0,
        }

        # Apply feedback configuration to scenes
        for scene_index in range(2):
            scene = self._session.scene(scene_index)
            scene.set_scene_value(feedback_config["Scene"])
            scene.set_no_scene_value(feedback_config["NoScene"])
            scene.set_triggered_value(feedback_config["SceneTriggered"])

            # Apply to all clips in scene
            for track_index in range(4):
                clip_slot = scene.clip_slot(track_index)
                clip_slot.set_triggered_to_play_value(feedback_config["ClipTriggeredPlay"])
                clip_slot.set_triggered_to_record_value(feedback_config["ClipTriggeredRecord"])
                clip_slot.set_started_value(feedback_config["ClipStarted"])
                clip_slot.set_stopped_value(feedback_config["ClipStopped"])
                clip_slot.set_recording_value(feedback_config["ClipRecording"])

        # Highlight this session
        self.set_highlighting_session_component(self._session)
        self.refresh_state()

    def _create_transport(self):
        """Create transport component"""
        self._transport = TransportComponent()
        self._transport.set_stop_button(self.stop)
        self._transport.set_play_button(self.play)

    def _create_mixer(self):
        """Create mixer component"""
        self._mixer = MixerComponent(8, 4)

    def disconnect(self):
        """Clean up on disconnect"""
        super(SMK_AbletonPush, self).disconnect()
        self.log_message("SMK Ableton Push: Disconnected")


def create_instance(c_instance):
    return SMK_AbletonPush(c_instance)
