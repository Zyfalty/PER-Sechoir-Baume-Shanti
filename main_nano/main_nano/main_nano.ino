// ENIB 2026-2027
// PER Module
// Project Sechoir Baume Shanti
// intended for Arduino Nano every

// External links
// Temperature/Humidity sensor : https://www.seeedstudio.com/Grove-I2C-High-Accuracy-Temp-Humi-Sensor-SHT35.html
// Serial to CAN module : https://docs.longan-labs.cc/1030001/

// libraries
#include "Seeed_SHT35.h"

// Can ids (link with other arduino cards via the longan module)
#define ARDUINO_GIGA_ID 1
#define BROADCAST_ID    2
#define DEFAULT_ID      4

// Debug mode
#define FCT_ID_DEBUG    0

#define DEBUG           0

unsigned int my_id = DEFAULT_ID;
// set fct_id to the default value
// possible values are :
// 0×0 : test/debug
// 0×1 : ask for temperature and humidity (sent by Giga only)
// 0×2 : temperature and humidity are XX / XX (sent by Nano only)
// 0×3 : ask for new ID (sent by Nano only)
// 0×4 : give new ID (sent by Giga only)
// 0×5 : notify of new ID (sent by Nano only)
// 0x6 : notify of read value fail (sent by Nano only)
unsigned int fct_id = FCT_ID_DEBUG;

// I2C communication pins (link with temp/hum sensor via I2C)
#define SDAPIN  A4
#define SCLPIN  A5

SHT35 sensor(SCLPIN);

#if DEBUG
void print_monitor_debug(unsigned char can_msg[14]){
  Serial.println("----------------------------------------");
  Serial.print("Sent msg with id : ");
  Serial.println(my_id);
  Serial.print("fct_id is : ");
  Serial.println(fct_id);
  Serial.print("The message is : ");
  for(int i=0;i<14;i++){
    Serial.print(can_msg[i]);
    Serial.print("  ");
  }
  Serial.println();
}
#endif


void setup_id(){
  // set id to default
  my_id = DEFAULT_ID;
  // ask the Giga card for an id
  fct_id = 0x3; // used to ask for a new available id

  unsigned char can_msg[14] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0};

  can_msg[0] = my_id>>24;        // id3
  can_msg[1] = my_id>>16&0xff;   // id2
  can_msg[2] = my_id>>8&0xff;    // id1
  can_msg[3] = my_id&0xff;       // id0
    
  can_msg[6] = fct_id;

#if DEBUG
  print_monitor_debug(can_msg);
#endif

  Serial1.write(can_msg,14);
}

void notify_changed_id(){
  fct_id = 5; // used to notify others that the id is used

  unsigned char can_msg[14] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0};

  can_msg[0] = BROADCAST_ID>>24;        // id3
  can_msg[1] = BROADCAST_ID>>16&0xff;   // id2
  can_msg[2] = BROADCAST_ID>>8&0xff;    // id1
  can_msg[3] = BROADCAST_ID&0xff;       // id0
    
  can_msg[6] = fct_id;
    
  for(int i=0; i<8; i++){
    can_msg[7+i] = my_id>>(48-8*i)&0xff;
  }

#if DEBUG
  print_monitor_debug(can_msg);
#endif

  Serial1.write(can_msg,14);
}

void change_id(char *buff){
  // set the id to the one received from the Arduino Giga
  my_id = buff;
  // notify all of my new id
  notify_changed_id();
}

void check_id(char *buff){
  // check if id is the same as the one someone notified, if so, reset id
  unsigned int notified_id = buff;
  if (my_id == notified_id){
    setup_id();
  }
}

void send_failed_to_read(){
  fct_id = 6; // used to signal that it couldn't read the data

  unsigned char can_msg[14] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0};

  can_msg[0] = my_id>>24;        // id3
  can_msg[1] = my_id>>16&0xff;   // id2
  can_msg[2] = my_id>>8&0xff;    // id1
  can_msg[3] = my_id&0xff;       // id0
    
  can_msg[6] = fct_id;

#if DEBUG
  print_monitor_debug(can_msg);
#endif

  // no data to send
  Serial1.write(can_msg,14);
}

void send_temp_hum(){
  // send measured temperature and humidity to the Arduino Giga
  u16 value = 0;
  u8 data[6] = {0};
  float temp, hum;  // temp en decimal en °C et hum en decimal en %
  if (NO_ERROR != sensor.read_meas_data_single_shot(HIGH_REP_WITH_STRCH, &temp, &hum)){
    send_failed_to_read();
  } else {
    fct_id = 2; // used to send temperature and humidity

    unsigned char can_msg[14] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0};
    // can_msg : id,id,id,id ; ext=0,rtr=0 ; fct_id ;temp,temp,temp ; 0 ; hum,hum,hum

    can_msg[0] = my_id>>24;        // id3
    can_msg[1] = my_id>>16&0xff;   // id2
    can_msg[2] = my_id>>8&0xff;    // id1
    can_msg[3] = my_id&0xff;       // id0
      
    can_msg[6] = fct_id;
    
    // Put the temp data on bytes 7, 8 and 9
    for(int i=0; i<3; i++){
      can_msg[7+i] = byte(temp)>>(16-8*i)&0xff;
    }
    // Put the hum data on bytes 11, 12 and 13
    for(int i=0; i<3; i++){
      can_msg[11+i] = byte(hum)>>(16-8*i)&0xff;
    }

#if DEBUG
    print_monitor_debug(can_msg);
#endif

    Serial1.write(can_msg,14);
    }
}

void setup() {
#if DEBUG
  // init Serial monitor
  Serial.begin(9600);
#endif
  // init UART baudrate to 9600
  Serial1.begin(9600);
  // setup longan parameters
  Serial1.print("+++");                        // init config mode
  delay(50);
  Serial1.println("AT+C=08");                  // set CAN baud rate to '08' => 50k/s
  delay(50);
  Serial1.println("AT+F=[0][0][00000001]");    // read messages from ID 1 (the aduino giga)
  delay(50);
  Serial1.println("AT+F=[0][0][00000002]");    // read broadcasted messages
  delay(50);
  Serial1.println("AT+Q");                     // switch back to normal mode
  delay(50);

  sensor.init();
  
  // setup_id() must be the last operation to be done in the setup as it will
  // ask the arduino for an answer which are read only in the loop 
  setup_id();
}

void loop() {
  // 
  int len = 0;
  unsigned char dta[20];
  unsigned char buff[7];

#if DEBUG
  if(Serial.available()>0){
    int cmd = Serial.read();
    switch(cmd){
      case 49 : //'1'
        send_temp_hum();
        break;
      case 50 : //'2'
        change_id(buff);
        break;
      case 51 : //'3'
        check_id(buff);
        break;
    }
  }
#endif

  while (Serial1.available() > 0) {
    dta[len++] = Serial1.read();
    if (len==12){
      break;
    }
  }
  // operations on received data to determine received cmde
  if (len==12){  // just to safeguard
    // extract the fct_id
    unsigned int fct_to_call = dta[4];
    // store the content of the message in a buffer
    for(int i=0; i<7; i++){
      buff[i] = dta[i+4];
    }
    // use appropriate function
    switch(fct_to_call){
      // 0×0 : test/debug => nothing to do
      case 0x1 :  // 0×1 : ask for temperature and humidity (sent by Giga only)
        send_temp_hum();
        break;
      // 0×2 : temperature and humidity are XX / XX (sent by Nano only) => should not be received
      // 0×3 : ask for new ID (sent by Nano only) => should not be received
      case 0x4 :  // 0×4 : give new ID (sent by Giga only)
        change_id(buff);
        break;
      case 0x5 :  // 0×5 : notify of new ID (sent by Nano only)
        check_id(buff);
        break;
      // 0x6 : notify of read value fail (sent by Nano only)
    }
  }
}
