#ifndef EEPROM_MAP_H
#define EEPROM_MAP_H

#include "config.h"
#include "calibration.h"

#define EEPROM_SIZE 2048
#define BUTTON_NOTES_ADDR 0
#define POT_CC_ADDR (NUM_BUTTONS * sizeof(int))
#define POT_TYPES_ADDR (POT_CC_ADDR + NUM_POTS * sizeof(int))
#define MIDI_CHANNEL_ADDR (POT_TYPES_ADDR + NUM_POTS * sizeof(int))
#define LED_COLOR_ON_ADDR (MIDI_CHANNEL_ADDR + sizeof(int))
#define LED_COLOR_OFF_ADDR (LED_COLOR_ON_ADDR + sizeof(uint32_t))
#define BANK_ENABLED_ADDR (LED_COLOR_OFF_ADDR + sizeof(uint32_t))
#define BANK_BUTTON_ADDR (BANK_ENABLED_ADDR + sizeof(int))
#define CURRENT_BANK_ADDR (BANK_BUTTON_ADDR + sizeof(int))
#define POT_CALIBRATION_ADDR (CURRENT_BANK_ADDR + sizeof(int))
#define WIFI_CREDENTIALS_ADDR (POT_CALIBRATION_ADDR + NUM_POTS * sizeof(PotCalibration))
#define WIFI_SSID_ADDR WIFI_CREDENTIALS_ADDR
#define WIFI_PASSWORD_ADDR (WIFI_SSID_ADDR + 64)
#define BANK_DATA_ADDR (WIFI_PASSWORD_ADDR + 64)
#define BANK_SIZE ((NUM_BUTTONS + NUM_POTS + NUM_POTS) * sizeof(int))

#endif
