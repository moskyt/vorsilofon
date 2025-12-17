#include "M5Atom.h"
#include "UNIT_8ENCODER.h"
#include <Toggle.h>
#include <M5UnitSynth.h>
#include "unit_byte.hpp"

// synth
const int period = (60000 / 2) / 90;

const int n_tones = 8;
const int n_ticks = 8;
const int n_instruments = 8;
int instruments[n_instruments] {
  ElGrdPiano_3,
  Marimba,
  Xylophone,
  PizzicatoStrings,
  PanFlute,
  SopranoSax,
  Trombone,
  PickedBass
};

uint32_t colors[n_tones+1] = {
    0x000000,
    0x880000, // Red
    0x884400, // Orange
    0x888800, // Yellow
    0x008800, // Green
    0x008888, // Cyan
    0x000088, // Blue
    0x220044, // Indigo
    0x440088  // Violet
};
int pitches[n_tones*2+1] = {0,NOTE_C4, NOTE_D4, NOTE_E4, NOTE_F4, NOTE_G4, NOTE_A4, NOTE_B4, NOTE_C5, NOTE_D5, NOTE_E5, NOTE_F5, NOTE_G5, NOTE_A5, NOTE_B5, NOTE_C6};
int tones[n_ticks] = {1,2,3,4,5,5,5,5};
uint8_t play[n_ticks]  = {1,1,1,1,1,0,1,0};
uint8_t buttons_raw[n_ticks];
Toggle* buttons[n_ticks];

// 8-rotaryencoder array (i2c)
UNIT_8ENCODER encoders;
// MIDI synth 
M5UnitSynth synth;

// effect selector
UnitByte switches;
int note_divider = 1;
int transpose = 0;
int duty = 9;
int second_voice = 0;

// flag to redraw lights
bool update_melody_lights = true;

enum GlobalStates { STATE_READY, STATE_PLAYING };

enum GlobalStates global_state;

void render_play() {
  M5.dis.clear();
  M5.dis.drawpix( 0+15, 0x228822);
  M5.dis.drawpix( 1+15, 0x228822);
  M5.dis.drawpix( 2+15, 0x228822);
  M5.dis.drawpix( 3+15, 0x228822);
  M5.dis.drawpix( 4+15, 0x228822);
  M5.dis.drawpix( 1+10, 0x228822);
  M5.dis.drawpix( 2+10, 0x228822);
  M5.dis.drawpix( 3+10, 0x228822);
  M5.dis.drawpix( 2+ 5, 0x228822);
}


void render_stop() {
  M5.dis.clear();
  M5.dis.drawpix( 6, 0x660000);
  M5.dis.drawpix( 7, 0x660000);
  M5.dis.drawpix( 8, 0x660000);
  M5.dis.drawpix(11, 0x660000);
  M5.dis.drawpix(12, 0x660000);
  M5.dis.drawpix(13, 0x660000);
  M5.dis.drawpix(16, 0x660000);
  M5.dis.drawpix(17, 0x660000);
  M5.dis.drawpix(18, 0x660000);
}

void setup()
{
  M5.begin(false, false, true);
  Serial.begin(115200);
  delay(500);
  Serial.println("HELO");

  Serial.println("INIT display ...");
  M5.dis.clear();
  M5.dis.drawpix(12, 0xffffff);
  delay(500);  
  
  Serial.println("INIT i2c ...");
  //Wire.begin(25, 21);
  delay(500);  

  M5.dis.drawpix( 7, 0xffffff);
  M5.dis.drawpix(17, 0xffffff);

  Serial.println("INIT synth...");
  synth.begin(&Serial2, UNIT_SYNTH_BAUD, 19, 22);
  delay(500);  

  M5.dis.drawpix(11, 0xffffff);
  M5.dis.drawpix(13, 0xffffff);

  Serial.println("INIT encoders ...");
  encoders.begin(&Wire, ENCODER_ADDR, 26, 32, 100000L);
  delay(500);
  encoders.setAllLEDColor(0x111111);
  delay(500);
  encoders.setLEDColor(8,0);
  for (int i = 0; i < n_ticks; i++) {
    encoders.setEncoderValue(i, (tones[i]-1)*2);
  }
  M5.dis.drawpix( 6, 0xffffff);
  M5.dis.drawpix( 8, 0xffffff);
  M5.dis.drawpix(16, 0xffffff);
  M5.dis.drawpix(18, 0xffffff);

  Serial.println("INIT switches ...");
  switches.begin(&Wire1, 0x46, 25, 21, 400000);
  Serial.printf("Switch Status:%d\n", switches.getSwitchStatus());
  delay(500);

  M5.dis.drawpix( 2, 0xffffff);
  M5.dis.drawpix(22, 0xffffff);

  for (uint8_t i = 0; i < 8; i++) {
      uint8_t switchStatus8Bytes = switches.getSwitchStatus(i);
      Serial.print("Switch Status Byte ");
      Serial.print(i);
      Serial.print(": ");
      Serial.println(switchStatus8Bytes);
  }
  switches.setLEDShowMode(BYTE_LED_MODE_DEFAULT);
  for (int i = 0; i < 8; i++) {
    switches.setSwitchOffRGB888(i, 0x880000);
    switches.setSwitchOnRGB888(i, 0x4499FF);
  }
  delay(500);

  M5.dis.drawpix(10, 0xffffff);
  M5.dis.drawpix(14, 0xffffff);

  switches.setFlashWriteBack();
  delay(500);

  Serial.println("INIT buttons ...");
  for (int i = 0; i < n_ticks; i++) {
    Serial.print("Button ");
    Serial.print(i);
    Serial.print(" : raw = ");
    buttons_raw[i] = encoders.getButtonStatus(i);
    Serial.print(buttons_raw[i]);
    buttons[i] = new Toggle(&buttons_raw[i]);
    buttons[i]->begin(255,255);
    buttons[i]->setInputMode(buttons[i]->inputMode::input_byte);
    buttons[i]->setToggleTrigger(0);
    buttons[i]->setInputInvert(true);
    buttons[i]->poll();
    Serial.print(" pressed = ");
    Serial.print(buttons[i]->isPressed());
    buttons[i]->setToggleState(1-play[i]);
    Serial.print(" toggle = ");
    Serial.print(buttons[i]->toggle());
    Serial.println();
  }

  Serial.println("INIT OK");
  
  global_state = STATE_READY;
  render_play();
}

void steps(int n) {
  if (global_state != STATE_READY) 
  for (int i = 0; ((i < n) && (global_state == STATE_PLAYING)); ++i) {
     delay(period / note_divider / 10);

     M5.update();
     if (M5.Btn.wasPressed()) {
       render_play();
       global_state = STATE_READY;
       break;
     }
  }
}

void perform_play() {
  for (int i = 0; ((i < n_ticks) && (global_state == STATE_PLAYING)); i++) {
    if (play[i]) {
      synth.setNoteOn(0, pitches[tones[i] + transpose], 127);
      if (second_voice) synth.setNoteOn(0, pitches[tones[i] + transpose] + second_voice, 127);
    }
    steps(duty);
    if (play[i]) {
      synth.setNoteOff(0, pitches[tones[i] + transpose], 127);
      if (second_voice) synth.setNoteOff(0, pitches[tones[i] + transpose] + second_voice, 127);
    } 
    steps(10 - duty);
  }
}

void update_fx() {
#ifdef DEBUG    
  Serial.printf("Switch Status:%d\n", switches.getSwitchStatus());
#endif 
  uint8_t sw0 = switches.getSwitchStatus(7);
  uint8_t sw1 = switches.getSwitchStatus(6);
  uint8_t sw2 = switches.getSwitchStatus(5);
  uint8_t sw3 = switches.getSwitchStatus(4);
  uint8_t sw4 = switches.getSwitchStatus(3);
  uint8_t sw5 = switches.getSwitchStatus(2);
  uint8_t sw6 = switches.getSwitchStatus(1);
  uint8_t sw7 = switches.getSwitchStatus(0);
  
  int instrument = sw5+sw6*2+sw7*4;
  synth.setInstrument(0, 0, instruments[instrument]);

#ifdef DEBUG    
  Serial.println(sw0);
  Serial.println(sw1);
  Serial.println(sw2);
  Serial.println(sw3);
  Serial.println(sw4);
  Serial.println(instrument);
 #endif 

  if (sw0 == 1) {
#ifdef DEBUG    
    Serial.println("louder!");
#endif
    synth.setMasterVolume(127);
  } else {
    synth.setMasterVolume(64);
  }

  if (sw1 == 1) {
#ifdef DEBUG    
    Serial.println("faster!");
#endif    
    note_divider = 2;
  } else {
    note_divider = 1;
  }

  if (sw2 == 1) {
#ifdef DEBUG    
    Serial.println("higher!");
#endif
    transpose = 7;
  } else {
    transpose = 0;
  }

  if (sw3 == 1) {
#ifdef DEBUG    
    Serial.println("staccato!");
#endif
    duty = 2;
  } else {
    duty = 9;
  }

  if (sw4 == 1) {
#ifdef DEBUG    
    Serial.println("on top!");
#endif
    second_voice = 12;
  } else {
    second_voice = 0;
  }
}

void update_note_buttons() {
  // handle buttons
  for (int i = 0; i < n_ticks; i++) {
    // read data from button and update stuff downstream
    buttons_raw[i] = encoders.getButtonStatus(i);
    buttons[i]->poll();
    uint8_t old_play = play[i];
    play[i] = buttons[i]->toggle();
    if (old_play != play[i]) update_melody_lights = true;
  }
}

void loop() {
  M5.update();  

  // handle encoders
  for (int i = 0; i < n_ticks; i++) {
    int pos = encoders.getEncoderValue(i);
    while (pos < 0) {
      pos += 2 * n_tones;
      if (pos % 2 == 1) pos += 1;
      if (pos == 2*n_tones) pos = 0;
      encoders.setEncoderValue(i, pos);
    }
    while (pos >= 2 * n_tones) {
      pos -= 2 * n_tones;
      if (pos % 2 == 1) pos -= 1;
      encoders.setEncoderValue(i, pos);
    }
    int val = pos/2 + 1;
#ifdef DEBUG    
    Serial.print(i);
    Serial.print(" ");
    Serial.print(pos);
    Serial.print(" ");
    Serial.print(val);
    Serial.print(" | ");
 #endif   
    if (tones[i] != val) {
      tones[i] = val;
      update_melody_lights = true;
    }

    if (i & 0x01) update_note_buttons();
  }
#ifdef DEBUG    
  Serial.println("");
#endif

  if (update_melody_lights) {
    // draw
    for (int i = 0; i < n_ticks; i++) {
      if (play[i]) {
        encoders.setLEDColor(i, colors[tones[i]]);
      } else {
        encoders.setLEDColor(i, colors[0]);
      }
    }
    update_melody_lights = false;
  }

  update_note_buttons();

  if (M5.Btn.wasPressed()) {
    if (global_state == STATE_READY) {
      // do play
      global_state = STATE_PLAYING;
      render_stop();
      update_fx();
      perform_play();
      render_play();
      global_state = STATE_READY;
    }
  }
}