#include <Arduino.h>
#include <SPI.h>

// LUMI J8 write-only LCD; see docs/LCD.md before connecting.
// GPIO13/14 drive isolated original Q2/Q4 control inputs, never J8.11/10.
namespace {
constexpr int MOSI_PIN=11, SCK_PIN=12, CS_PIN=10, DC_PIN=9, RESET_PIN=8;
constexpr int Q2_PIN=13, Q4_PIN=14, PWM_CHANNEL=0;
constexpr uint16_t WIDTH=240, HEIGHT=400;
constexpr uint32_t SPI_HZ=40000000;
SPIClass panel(FSPI);
uint8_t rowBuffer[WIDTH*2];
void sendByte(bool data, uint8_t value) {
    panel.beginTransaction(SPISettings(SPI_HZ, MSBFIRST, SPI_MODE0));
    digitalWrite(DC_PIN,data?HIGH:LOW);
    digitalWrite(CS_PIN,LOW);
    panel.transfer(value);
    digitalWrite(CS_PIN,HIGH);
    panel.endTransaction();
}
void command(uint8_t v) { sendByte(false,v); }
void data(uint8_t v) { sendByte(true,v); }
void window(uint16_t x0,uint16_t y0,uint16_t x1,uint16_t y1) {
    command(0x2A); data(x0>>8); data(x0); data(x1>>8); data(x1);
    command(0x2B); data(y0>>8); data(y0); data(y1>>8); data(y1);
}
void brightness(unsigned percent) {
    if(percent>100)percent=100;
    ledcWrite(PWM_CHANNEL,255-(percent*255+50)/100);
}
void beginPixels() {
    window(0,0,WIDTH-1,HEIGHT-1);
    command(0x2C);
    panel.beginTransaction(SPISettings(SPI_HZ,MSBFIRST,SPI_MODE0));
    digitalWrite(DC_PIN,HIGH); digitalWrite(CS_PIN,LOW);
}
void endPixels() {
    digitalWrite(CS_PIN,HIGH); panel.endTransaction();
}
void draw(uint16_t solid,bool pattern) {
    static const uint16_t bars[]={0xF800,0x07E0,0x001F,0xFFFF,0x0000,0xFFE0,0xF81F,0x07FF};
    uint32_t start=micros();
    beginPixels();
    for(unsigned y=0;y<HEIGHT;y++) {
        for(unsigned x=0;x<WIDTH;x++) {
            uint16_t c=solid;
            if(pattern) {
                if(x==0||x==WIDTH-1||y==0||y==HEIGHT-1)c=0xFFFF;
                else if(y<200)c=bars[x*8/WIDTH];
                else if(y<300){unsigned v=x*255/(WIDTH-1);c=((v>>3)<<11)|((v>>2)<<5)|(v>>3);}
                else c=((x/16+y/16)&1)?0xFFFF:0x001F;
            }
            rowBuffer[2*x]=c>>8;rowBuffer[2*x+1]=c;
        }
        panel.writeBytes(rowBuffer,sizeof(rowBuffer));
        if((y&31)==31)yield();
    }
    endPixels();
    uint32_t elapsed=micros()-start;
    Serial.printf("[TX] %lu bytes, %.2f ms, %.2f FPS equivalent\n",(unsigned long)WIDTH*HEIGHT*2,elapsed/1000.0,elapsed?1000000.0/elapsed:0.0);
}
void initialize() {
    digitalWrite(RESET_PIN,LOW);delay(50);
    digitalWrite(RESET_PIN,HIGH);delay(50);
    command(0x01);delay(50);
    command(0x36);data(0xC0);
    command(0x3A);data(0x55);
    command(0x11);delay(250);
    draw(0,false);
    command(0x29);delay(100);
    draw(0,true);
}
}
void setup() {
    pinMode(Q2_PIN,INPUT);pinMode(Q4_PIN,INPUT);
    Serial.begin(115200);
    pinMode(CS_PIN,OUTPUT);digitalWrite(CS_PIN,HIGH);
    pinMode(DC_PIN,OUTPUT);digitalWrite(DC_PIN,HIGH);
    pinMode(RESET_PIN,OUTPUT);digitalWrite(RESET_PIN,HIGH);
    panel.begin(SCK_PIN,-1,MOSI_PIN,CS_PIN); // No MISO on LCD flex.
    delay(300);
    ledcSetup(PWM_CHANNEL,1000,8);
    ledcWrite(PWM_CHANNEL,255);
    ledcAttachPin(Q2_PIN,PWM_CHANNEL);
    brightness(75);
    digitalWrite(Q4_PIN,HIGH);pinMode(Q4_PIN,OUTPUT);
    delay(300);
    initialize();
    Serial.println("LUMI 240x400 | SPI write only | t pattern, r reset, R/G/B/W/K fill, +/- brightness");
}
void loop() {
    static unsigned duty=75;
    while(Serial.available()) {
        switch(Serial.read()) {
            case 't':draw(0,true);break;
            case 'r':initialize();break;
            case 'R':draw(0xF800,false);break;
            case 'G':draw(0x07E0,false);break;
            case 'B':draw(0x001F,false);break;
            case 'W':draw(0xFFFF,false);break;
            case 'K':draw(0,false);break;
            case '+':duty=duty>=95?100:duty+5;brightness(duty);Serial.printf("PWM %u%% LOW\n",duty);break;
            case '-':duty=duty<=5?0:duty-5;brightness(duty);Serial.printf("PWM %u%% LOW\n",duty);break;
        }
    }
    delay(1);
}
