#ifndef MIDI_CONTROLS_H
#define MIDI_CONTROLS_H

#include <Control_Surface.h>
#include "config.h"

extern USBMIDI_Interface midi;
extern BluetoothMIDI_Interface bmidi;
extern HardwareSerialMIDI_Interface serialmidi;
extern BidirectionalMIDI_PipeFactory<3> pipes;

extern NoteButton* buttons[NUM_BUTTONS];
extern CCPotentiometer* ccPotentiometers[NUM_POTS];
extern PBPotentiometer* pbPotentiometers[NUM_POTS];

void initializeMIDIControls();
void reinitializeMIDIControls();

#if BANK_ENABLED && WEB_CONFIG_ENABLED
void switchToBank(int newBank);
void checkBankSwitch();
#endif

#endif
