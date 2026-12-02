// HW-787AB input bridge for the Adafruit ATtiny1616 seesaw breakout (#5690).
// Stock Adafruit seesaw peripheral firmware + the rotary-encoder module.
//
//   seesaw pin 0  <- HW-787AB TRA (encoder A)
//   seesaw pin 1  <- HW-787AB TRB (encoder B)
//   seesaw pin 2  <- HW-787AB PSH (encoder push)   } read as seesaw GPIO
//   seesaw pin 3  <- HW-787AB CON (Confirm)        } (host enables pull-ups)
//   seesaw pin 4  <- HW-787AB BAK (Back)           }
//
// Host side: any seesaw library, e.g. CircuitPython adafruit_seesaw:
//   ss.encoder_position(0), ss.encoder_delta(0), ss.digital_read_bulk(...)
//
// Build (Mac):  arduino-cli compile --fqbn megaTinyCore:megaavr:atxy6:chip=1616,clock=10internal
//                 --output-dir firmware/build firmware/hw787_seesaw
// Flash (Pi):   pymcuprog -t uart -u /dev/ttyAMA0 -d attiny1616 write -f hw787_seesaw.ino.hex --erase --verify

#define PRODUCT_CODE            7870      // custom ID so the host can tell it from stock 5690
#define CONFIG_I2C_PERIPH_ADDR  0x49

#define CONFIG_INTERRUPT_PIN    6         // unused in the 4-wire build, but harmless

#define CONFIG_ADDR_0_PIN       12
#define CONFIG_ADDR_1_PIN       13

#define CONFIG_ADC              1
#define CONFIG_PWM              1
#define CONFIG_NEOPIXEL         0
#define CONFIG_EEPROM           1

// ============== ENCODER ==============
#define CONFIG_ENCODER          1
#define CONFIG_NUM_ENCODERS     1
#define CONFIG_ENCODER0_A_PIN   0
#define CONFIG_ENCODER0_B_PIN   1

#include "Adafruit_seesawPeripheral.h"

void setup() {
  delay(1);
  Adafruit_seesawPeripheral_begin();
}

void loop() {
  Adafruit_seesawPeripheral_run();
}
