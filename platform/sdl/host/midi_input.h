#pragma once

typedef struct MidiInput MidiInput;

MidiInput* midi_input_open(UINT device, const char* selection);
UINT midi_input_read(MidiInput* input, UINT8* data);
void midi_input_close(MidiInput* input);
