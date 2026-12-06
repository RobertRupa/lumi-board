#include <Arduino.h>
#include <SPI.h>
#include <initializer_list>
#include <ctype.h>
#include <stdlib.h>
constexpr int PIN_MOSI=11, PIN_SCK=12, PIN_CS=10, PIN_DC=9, PIN_RST=8;
constexpr int PIN_Q2=13, PIN_Q4=14, PWM_CH=0;
bool pwmAttached=false, inverted=false;
uint16_t W=240,H=320;
uint8_t mode=SPI_MODE0, madctl=0x48;
bool alternate=false, cycle=false;
uint32_t lastFrame=0;
unsigned frame=0;
SPIClass lcd(FSPI);
uint32_t hz=100000;
void beginWrite(bool data){lcd.beginTransaction(SPISettings(hz,MSBFIRST,mode));digitalWrite(PIN_DC,data?HIGH:LOW);digitalWrite(PIN_CS,LOW);}
void endWrite(){digitalWrite(PIN_CS,HIGH);lcd.endTransaction();}
void cmd(uint8_t c){beginWrite(false);lcd.transfer(c);endWrite();}
void data8(uint8_t v){beginWrite(true);lcd.transfer(v);endWrite();}
void reg(uint8_t c,std::initializer_list<uint8_t> bytes){beginWrite(false);lcd.transfer(c);digitalWrite(PIN_DC,HIGH);for(auto b:bytes)lcd.transfer(b);endWrite();}
void window(uint16_t x,uint16_t y,uint16_t w,uint16_t h){uint16_t x1=x+w-1,y1=y+h-1;reg(0x2a,{uint8_t(x>>8),uint8_t(x),uint8_t(x1>>8),uint8_t(x1)});reg(0x2b,{uint8_t(y>>8),uint8_t(y),uint8_t(y1>>8),uint8_t(y1)});}
void rect(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t color){
 if(!w||!h||x>=W||y>=H||w>W-x||h>H-y)return;
 window(x,y,w,h);uint8_t buf[512];for(size_t i=0;i<sizeof(buf);i+=2){buf[i]=color>>8;buf[i+1]=color;}
 uint32_t remaining=uint32_t(w)*h*2;beginWrite(false);lcd.transfer(0x2c);digitalWrite(PIN_DC,HIGH);
 while(remaining){uint32_t n=remaining>sizeof(buf)?sizeof(buf):remaining;lcd.writeBytes(buf,n);remaining-=n;}endWrite();
}
void fill(uint16_t c){rect(0,0,W,H,c);}
void initLcd(){
 digitalWrite(PIN_RST,HIGH);delay(1);digitalWrite(PIN_RST,LOW);delay(150);digitalWrite(PIN_RST,HIGH);delay(150);
 cmd(0x01);delay(150);
 if(alternate){reg(0xcf,{0x00,0xc1,0x30});reg(0xed,{0x64,0x03,0x12,0x81});reg(0xe8,{0x85,0x00,0x78});reg(0xcb,{0x39,0x2c,0x00,0x34,0x02});reg(0xf7,{0x20});reg(0xea,{0,0});reg(0xc0,{0x23});reg(0xc1,{0x10});reg(0xc5,{0x3e,0x28});reg(0xc7,{0x86});reg(0xb1,{0x00,0x18});reg(0xb6,{0x08,0x82,0x27});reg(0xf2,{0});reg(0x26,{1});}else{
 reg(0xcb,{0x39,0x2c,0x00,0x34,0x02});reg(0xcf,{0x00,0xc1,0x30});reg(0xe8,{0x85,0x00,0x78});reg(0xea,{0x00,0x00});reg(0xed,{0x64,0x03,0x12,0x81});reg(0xf7,{0x20});
 reg(0xc0,{0x23});reg(0xc1,{0x10});reg(0xc5,{0x3e,0x28});reg(0xc7,{0x86});reg(0x3a,{0x55});reg(0xb1,{0x00,0x18});reg(0xb6,{0x08,0x82,0x27});reg(0xf2,{0x00});reg(0x26,{0x01});
 reg(0xe0,{0x0f,0x31,0x2b,0x0c,0x0e,0x08,0x4e,0xf1,0x37,0x07,0x10,0x03,0x0e,0x09,0x00});
 reg(0xe1,{0x00,0x0e,0x14,0x03,0x11,0x07,0x31,0xc1,0x48,0x08,0x0f,0x0c,0x31,0x36,0x0f});
 }
 reg(0x36,{madctl});reg(0x3a,{0x55});cmd(0x11);delay(250);cmd(0x29);delay(100);fill(0);
}
void pattern(){constexpr uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff,0x0000,0xffe0,0xf81f,0x07ff};for(int i=0;i<8;i++)rect(i*(W/8),0,W/8,H,colors[i]);rect(0,0,W,2,0xffff);rect(0,H-2,W,2,0xffff);rect(0,0,2,H,0xffff);rect(W-2,0,2,H,0xffff);rect(0,0,12,12,0xf800);rect(W-12,0,12,12,0x07e0);rect(0,H-12,12,12,0x001f);rect(W-12,H-12,12,12,0xffff);}
void test(){const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff,0x0000};const char* names[]={"RED","GREEN","BLUE","WHITE","BLACK"};for(int i=0;i<5;i++){Serial.printf("[TX] %s @ %lu Hz\n",names[i],(unsigned long)hz);fill(colors[i]);delay(900);}pattern();Serial.println("[TX] Pattern sent; visually verify display (no MISO).");}
// Raw transistor control only; never connect GPIO directly to J8.10/11.
void releaseQ2(){if(pwmAttached){ledcDetachPin(PIN_Q2);pwmAttached=false;}pinMode(PIN_Q2,INPUT);}
void rawQ2(int level){releaseQ2();digitalWrite(PIN_Q2,level);pinMode(PIN_Q2,OUTPUT);}
void rawQ4(int level){digitalWrite(PIN_Q4,level);pinMode(PIN_Q4,OUTPUT);}
void pwmQ2(int percent){
 if(!pwmAttached){ledcSetup(PWM_CH,1000,8);ledcWrite(PWM_CH,inverted?255:0);ledcAttachPin(PIN_Q2,PWM_CH);pwmAttached=true;}
 unsigned duty=(percent*255+50)/100;
 ledcWrite(PWM_CH,inverted?255-duty:duty);
 Serial.printf("Q2 requested PWM=%d%% inverted=%d\n",percent,inverted);
}
void busStart(){pinMode(PIN_CS,OUTPUT);digitalWrite(PIN_CS,HIGH);pinMode(PIN_DC,OUTPUT);digitalWrite(PIN_DC,HIGH);pinMode(PIN_RST,OUTPUT);digitalWrite(PIN_RST,HIGH);lcd.begin(PIN_SCK,-1,PIN_MOSI,PIN_CS);}
void probe(int pin){
 cycle=false;lcd.end();
 // Hold panel in reset during isolated signal tests; no power GPIO toggling.
 const int pins[]={PIN_SCK,PIN_MOSI,PIN_CS,PIN_DC,PIN_RST};
 for(int p:pins){pinMode(p,OUTPUT);digitalWrite(p,p==PIN_CS?HIGH:LOW);}
 Serial.printf("GPIO%d: 5 Hz square wave for 3 seconds\n",pin);
 for(int i=0;i<15;i++){digitalWrite(pin,HIGH);delay(100);digitalWrite(pin,LOW);delay(100);}
 busStart();Serial.println("Probe complete. Send r to reinitialize.");
}
void help(){Serial.println("v0.4: slow=100kHz | m0..m3 SPI mode | u0/u1 LUMI/alternate init | mad XX hex | on/off | inv0/inv1 | loop/stop | g8..g12 probe | start0/start1 set verified Q4 level then init | status");Serial.println("t test | r reset/init | 1/5/a/b/c SPI MHz | q0/q1/qz Q4 low/high/Hi-Z | w0/w1/wz Q2 low/high/Hi-Z | p0..p100 Q2 PWM | i invert PWM (releases Q2) | z release both | ? help");}
void setup(){
 pinMode(PIN_Q2,INPUT);pinMode(PIN_Q4,INPUT);
 Serial.begin(115200);delay(1000);
 pinMode(PIN_CS,OUTPUT);digitalWrite(PIN_CS,HIGH);pinMode(PIN_DC,OUTPUT);digitalWrite(PIN_DC,HIGH);pinMode(PIN_RST,OUTPUT);digitalWrite(PIN_RST,HIGH);
 lcd.begin(PIN_SCK,-1,PIN_MOSI,PIN_CS);
 Serial.println("LUMI LCD TEST v0.4 | Q2 GPIO13/Q4 GPIO14 Hi-Z at boot");
 #if defined(LUMI_TARGET_N32R16)
 Serial.println("TARGET N32R16 | OPI flash / OPI PSRAM");
#elif defined(LUMI_TARGET_N16R8)
 Serial.println("TARGET N16R8 | QIO flash / OPI PSRAM");
#else
 Serial.println("TARGET N8R8 | QIO flash / OPI PSRAM");
#endif
 Serial.printf("Flash=%lu bytes PSRAM=%lu bytes\n",(unsigned long)ESP.getFlashChipSize(),(unsigned long)ESP.getPsramSize());
 help();Serial.println("Verify panel supply and Q4/Q2 wiring, then send r or start0/start1 (verified polarity only). No automatic initialization at boot.");
}
void execute(String s){
 s.trim();
 if(s=="stop"){cycle=false;return;}
 if(s=="loop"){cycle=true;frame=0;lastFrame=0;return;}
 if(s=="status"){Serial.printf("SPI %lu Hz mode=%u MADCTL=%02X profile=%s size=%ux%u cycle=%d\n",(unsigned long)hz,mode,madctl,alternate?"alternate":"LUMI",W,H,cycle);return;}
 cycle=false;
 if(s=="slow"){hz=100000;initLcd();test();}
 else if(s.length()==2&&s[0]=='m'&&s[1]>='0'&&s[1]<='3'){const uint8_t modes[]={SPI_MODE0,SPI_MODE1,SPI_MODE2,SPI_MODE3};mode=modes[s[1]-'0'];initLcd();test();}
 else if(s=="u0"||s=="u1"){alternate=s=="u1";initLcd();test();}
 else if(s.startsWith("mad ")&&s.length()==6&&isxdigit(s[4])&&isxdigit(s[5])){madctl=strtoul(s.c_str()+4,nullptr,16);W=(madctl&0x20)?320:240;H=(madctl&0x20)?240:320;reg(0x36,{madctl});test();}
 else if(s=="on")cmd(0x29);else if(s=="off")cmd(0x28);else if(s=="inv0")cmd(0x20);else if(s=="inv1")cmd(0x21);
 else if(s=="g8"||s=="g9"||s=="g10"||s=="g11"||s=="g12")probe(s.substring(1).toInt());
 else if(s=="start0"||s=="start1"){rawQ4(s=="start1"?HIGH:LOW);delay(300);initLcd();test();}
 else if(s=="t")test();else if(s=="r"){initLcd();test();}
 else if(s=="1"||s=="5"||s=="a"||s=="b"||s=="c"){hz=s=="1"?1000000:s=="5"?5000000:s=="a"?10000000:s=="b"?20000000:40000000;test();}
 else if(s=="q0")rawQ4(LOW);else if(s=="q1")rawQ4(HIGH);else if(s=="qz")pinMode(PIN_Q4,INPUT);
 else if(s=="w0")rawQ2(LOW);else if(s=="w1")rawQ2(HIGH);else if(s=="wz")releaseQ2();
 else if(s=="z"){releaseQ2();pinMode(PIN_Q4,INPUT);}
 else if(s=="i"){releaseQ2();inverted=!inverted;Serial.printf("PWM inverted=%d; Q2 released\n",inverted);}
 else if(s.startsWith("p")&&s.length()>=2&&s.length()<=4){
   bool valid=true;for(unsigned i=1;i<s.length();i++)if(s[i]<'0'||s[i]>'9')valid=false;
   int n=s.substring(1).toInt();if(valid&&n<=100)pwmQ2(n);else Serial.println("Invalid PWM");
 }else if(s=="?")help();else if(s.length())Serial.println("Unknown command; ? for help");
}
void loop(){static String line;while(Serial.available()){char c=Serial.read();if(c=='\r'||c=='\n'){if(line.length()){execute(line);line="";}}else if(line.length()<20)line+=c;else line="";}if(cycle&&(lastFrame==0||millis()-lastFrame>=1200)){const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff,0x0000};fill(colors[frame++%5]);lastFrame=millis();}delay(10);}
