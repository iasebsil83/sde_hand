// ---------------- EXT ----------------

//sensor
#include <Wire.h>

//nwk
#include <WiFi.h>
#include <AsyncUDP.h>






// ---------------- GBL DCL ----------------

//cfg: wifi
const int   WIFI__RETRY_DELAY = 500; //in ms
const char* WIFI__SSID        = "IANetwork";
const char* WIFI__PWD         = "lesbolosdu83";

//cfg: btn
const int BTN__PIN                             = 1;
const int BTN__CLICKING_TIME_ZONE__UPDATES_NBR = 200; //X updates long

//cfg: flex
const int FLEX__PIN                = 6;
const int FLEX__CHANGE_SENSIBILITY = 600;

//cfg: slide
const int SLIDE__PIN                = 5;
const int SLIDE__CHANGE_SENSIBILITY = 1300;

//cfg: mpu
const int MPU__PIN_SDA     = 8;
const int MPU__PIN_SCL     = 9;
const int MPU__MAIN_ADR    = 0x68;
const int MPU__WAKE_UP     = 0x6B;
const int MPU__GET_ALL     = 0x3B;
const int MPU__UPDATE_RATE = 200; //every X update

//cfg: gbl
const int SERIAL__BAUDRATE = 115200;
const int UPDATE_DELAY     = 4; //<=> 250 fps

//cfg: nwk
const int UDP__PORT = 5005;

//cfg: hand kind (1 bit)
const int32_t HAND__LEFT  = 0x00000000;
const int32_t HAND__RIGHT = 0x80000000;
const int32_t HAND__KIND  = HAND__RIGHT;

//sensorID (7 bits)
const int32_t SENSOR_ID__BTN   = 0x60000000;
const int32_t SENSOR_ID__SLIDE = 0x40000000;
const int32_t SENSOR_ID__FLEX  = 0x20000000;
const int32_t SENSOR_ID__MPU   = 0x00000000;

//sensors: tracking changes
bool    btnState_last;
int     btn_clickingTimeZone_pressNbr  = 0;
int     btn_clickingTimeZone_updateCnt = 0;
int32_t slideVal_last;
int32_t flexVal_last;
int     mpu_updateCnt = 0;

//nwk
AsyncUDP udp;






// ---------------- TOOLS ----------------

//send msg over nwk
void sendMsg_128(int32_t msg_chk1, int32_t msg_chk2, int32_t msg_chk3, int32_t msg_chk4) {
  int32_t msg[4];
  msg[0] = msg_chk1;
  msg[1] = msg_chk2;
  msg[2] = msg_chk3;
  msg[3] = msg_chk4;
  udp.broadcastTo((uint8_t*)msg, 0x10, UDP__PORT);
}

void sendMsg_32(int32_t msg) {
  udp.broadcastTo((uint8_t*)&msg, 0x04, UDP__PORT);
}






// ---------------- EXE ----------------

//ini
void setup() {
  Serial.begin(SERIAL__BAUDRATE); //dbg

  //btn
  pinMode(BTN__PIN, INPUT_PULLUP);
  btnState_last = digitalRead(BTN__PIN);

  //flex
  pinMode(FLEX__PIN, INPUT);
  flexVal_last = digitalRead(FLEX__PIN);

  //slide
  pinMode(SLIDE__PIN, INPUT);
  slideVal_last = digitalRead(SLIDE__PIN);

  //mpu wake up
  /*Wire.begin(MPU__PIN_SDA, MPU__PIN_SCL);
  Wire.beginTransmission(MPU__MAIN_ADR);
  Wire.write(MPU__WAKE_UP);
  Wire.write(0);
  Wire.endTransmission(true);*/

  //wifi
  WiFi.begin(WIFI__SSID, WIFI__PWD);
  while (WiFi.status() != WL_CONNECTED) {
    Serial.println("Connecting to WiFi..");
    delay(WIFI__RETRY_DELAY);
  }

  //start UDP stream on tgt port
  udp.connect(WiFi.localIP(), UDP__PORT);
}



//run
void loop() {

  //mpu
  mpu_updateCnt++;
  if(mpu_updateCnt > MPU__UPDATE_RATE) {

    //mpu: request all values
    Wire.beginTransmission(MPU__MAIN_ADR);
    Wire.write(MPU__GET_ALL);
    Wire.endTransmission(false);
    Wire.requestFrom(MPU__MAIN_ADR, 14, true); //7 * 2B values to read

    //read & store under 4*32b (to be sent as a big 128b)
    int32_t chk1 =
      HAND__KIND | SENSOR_ID__MPU |
      Wire.read() << 0x08 | Wire.read();
    int32_t chk2 =
      Wire.read() << 0x18 | Wire.read() << 0x10 |
      Wire.read() << 0x08 | Wire.read();
    int32_t chk3 =
      Wire.read() << 0x18 | Wire.read() << 0x10 |
      Wire.read() << 0x08 | Wire.read();
    int32_t chk4 =
      Wire.read() << 0x18 | Wire.read() << 0x10 |
      Wire.read() << 0x08 | Wire.read();
    sendMsg_128(chk1, chk2, chk3, chk4);
    Serial.printf("Sending MPU: %08x_%08x_%08x_%08x\n", chk1, chk2, chk3, chk4);

    //reset
    mpu_updateCnt = 0;
  }



  //btn change
  int32_t val = digitalRead(BTN__PIN);
  if (val != btnState_last) { 

    //update last status
    btnState_last = val;

    //rising edge (=just pressed)
    if(val){

      //start clicking time zone, if we are not already in one
      if(btn_clickingTimeZone_updateCnt == 0) {
        btn_clickingTimeZone_updateCnt = BTN__CLICKING_TIME_ZONE__UPDATES_NBR;
        btn_clickingTimeZone_pressNbr  = 0;
      }

      btn_clickingTimeZone_pressNbr++;
      sendMsg_32(HAND__KIND | SENSOR_ID__BTN | btn_clickingTimeZone_pressNbr);
      Serial.println("Sending BTN: " + String(btn_clickingTimeZone_pressNbr));
    }
  }
  if(btn_clickingTimeZone_updateCnt > 0) { btn_clickingTimeZone_updateCnt--; }



  //flex change
  val = analogRead(FLEX__PIN);
  if(val < flexVal_last - FLEX__CHANGE_SENSIBILITY || val > flexVal_last + FLEX__CHANGE_SENSIBILITY) {

    //send update
    sendMsg_32(HAND__KIND | SENSOR_ID__FLEX | val);
    Serial.println("Sending FLEX: " + String(val));

    //update last status
    flexVal_last = val;
  }

  //slide change
  val = analogRead(SLIDE__PIN);
  if(val < slideVal_last - SLIDE__CHANGE_SENSIBILITY || val > slideVal_last + SLIDE__CHANGE_SENSIBILITY) {

    //send update
    sendMsg_32(HAND__KIND | SENSOR_ID__SLIDE | val);
    Serial.println("Sending SLIDE: " + String(val));

    //update last status
    slideVal_last = val;
  }



  //update tempo
  delay(UPDATE_DELAY);
}
