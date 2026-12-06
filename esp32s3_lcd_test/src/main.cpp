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
bool alternate=false;
SPIClass lcd(FSPI);
uint32_t hz=5000000;
void beginWrite(bool data){lcd.beginTransaction(SPISettings(hz,MSBFIRST,mode));digitalWrite(PIN_DC,data?HIGH:LOW);digitalWrite(PIN_CS,LOW);}
void endWrite(){digitalWrite(PIN_CS,HIGH);lcd.endTransaction();}
void cmd(uint8_t c){beginWrite(false);lcd.transfer(c);endWrite();}
void data8(uint8_t v){beginWrite(true);lcd.transfer(v);endWrite();}
void reg(uint8_t c,std::initializer_list<uint8_t> bytes){beginWrite(false);lcd.transfer(c);digitalWrite(PIN_DC,HIGH);for(auto b:bytes)lcd.transfer(b);endWrite();}
void window(uint16_t x,uint16_t y,uint16_t w,uint16_t h){uint16_t x1=x+w-1,y1=y+h-1;reg(0x2a,{uint8_t(x>>8),uint8_t(x),uint8_t(x1>>8),uint8_t(x1)});reg(0x2b,{uint8_t(y>>8),uint8_t(y),uint8_t(y1>>8),uint8_t(y1)});}

// Cooperative jobs: each tick transfers at most one bounded horizontal strip.
// No SPI transaction remains open between ticks.
enum Job { IDLE, POWER_WAIT, RESET_LOW, RESET_HIGH, SW_RESET, SLEEP_WAIT, DISPLAY_WAIT, COLOR, HOLD, PATTERN, PROBE };
Job job=IDLE;
uint32_t due=0, lastHeartbeat=0;
bool repeat=false, heartbeat=true, initialized=false;
int q2=-1,q4=-1,pwm=-1, probePin=-1, probeEdges=0;
unsigned frame=0, region=0;
uint16_t rx=0,ry=0,rw=0,rh=0,rc=0,row=0;
const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff,0x0000,0xffe0,0xf81f,0x07ff};
const char* names[]={"RED","GREEN","BLUE","WHITE","BLACK"};
String line, history[8]; unsigned histCount=0; int histPos=-1, esc=0;
bool echo=true, overflow=false;
void prompt(){Serial.print("lumi> ");if(echo)Serial.print(line);}
void report(const char* msg){Serial.print("\r\n");Serial.println(msg);prompt();}
bool ready(){return int32_t(millis()-due)>=0;}
void busStart(){pinMode(PIN_CS,OUTPUT);digitalWrite(PIN_CS,HIGH);pinMode(PIN_DC,OUTPUT);digitalWrite(PIN_DC,HIGH);pinMode(PIN_RST,OUTPUT);digitalWrite(PIN_RST,HIGH);lcd.begin(PIN_SCK,-1,PIN_MOSI,PIN_CS);}
void cancel(bool announce=true){
 if(job==PROBE){busStart();initialized=false;}
 if(job>=POWER_WAIT&&job<=DISPLAY_WAIT){digitalWrite(PIN_RST,HIGH);initialized=false;}
 job=IDLE;repeat=false;digitalWrite(PIN_CS,HIGH);
 if(announce)report("[OK] Job stopped; Q2/Q4 unchanged");
}
void area(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t c){rx=x;ry=y;rw=w;rh=h;rc=c;row=0;}
bool strip(){
 if(row>=rh)return true;
 // <= 640 bytes per tick even at 100 kHz (about 51 ms).
 uint8_t buf[640];for(unsigned i=0;i<rw*2;i+=2){buf[i]=rc>>8;buf[i+1]=rc;}
 window(rx,ry+row,rw,1);beginWrite(false);lcd.transfer(0x2c);digitalWrite(PIN_DC,HIGH);lcd.writeBytes(buf,rw*2);endWrite();++row;
 return row>=rh;
}
void startColor(){job=COLOR;area(0,0,W,H,colors[frame]);char msg[80];snprintf(msg,sizeof(msg),"[TX] %s @ %lu Hz",names[frame],(unsigned long)hz);report(msg);}
void startTest(bool continuous){cancel(false);repeat=continuous;frame=0;startColor();}
void startInit(bool powerWait=false){cancel(false);initialized=false;job=powerWait?POWER_WAIT:RESET_LOW;due=millis()+(powerWait?300:150);if(!powerWait)digitalWrite(PIN_RST,LOW);report("[RUN] LCD reset/init");}
void registers(){
 if(alternate){reg(0xcf,{0x00,0xc1,0x30});reg(0xed,{0x64,0x03,0x12,0x81});reg(0xe8,{0x85,0x00,0x78});reg(0xcb,{0x39,0x2c,0x00,0x34,0x02});reg(0xf7,{0x20});reg(0xea,{0,0});reg(0xc0,{0x23});reg(0xc1,{0x10});reg(0xc5,{0x3e,0x28});reg(0xc7,{0x86});reg(0xb1,{0x00,0x18});reg(0xb6,{0x08,0x82,0x27});reg(0xf2,{0});reg(0x26,{1});}else{
 reg(0xcb,{0x39,0x2c,0x00,0x34,0x02});reg(0xcf,{0x00,0xc1,0x30});reg(0xe8,{0x85,0x00,0x78});reg(0xea,{0x00,0x00});reg(0xed,{0x64,0x03,0x12,0x81});reg(0xf7,{0x20});
 reg(0xc0,{0x23});reg(0xc1,{0x10});reg(0xc5,{0x3e,0x28});reg(0xc7,{0x86});reg(0x3a,{0x55});reg(0xb1,{0x00,0x18});reg(0xb6,{0x08,0x82,0x27});reg(0xf2,{0x00});reg(0x26,{0x01});
 reg(0xe0,{0x0f,0x31,0x2b,0x0c,0x0e,0x08,0x4e,0xf1,0x37,0x07,0x10,0x03,0x0e,0x09,0x00});
 reg(0xe1,{0x00,0x0e,0x14,0x03,0x11,0x07,0x31,0xc1,0x48,0x08,0x0f,0x0c,0x31,0x36,0x0f});
 }
 reg(0x36,{madctl});reg(0x3a,{0x55});cmd(0x11);
}
void patternRegion(){
 if(region<8){uint16_t w=W/8;area(region*w,0,w,H,colors[region]);}
 else if(region==8)area(0,0,W,2,0xffff);
 else if(region==9)area(0,H-2,W,2,0xffff);
 else if(region==10)area(0,0,2,H,0xffff);
 else if(region==11)area(W-2,0,2,H,0xffff);
 else if(region==12)area(0,0,12,12,0xf800);
 else if(region==13)area(W-12,0,12,12,0x07e0);
 else if(region==14)area(0,H-12,12,12,0x001f);
 else area(W-12,H-12,12,12,0xffff);
}
void tick(){
 switch(job){
 case IDLE:break;
 case POWER_WAIT:if(ready()){digitalWrite(PIN_RST,LOW);job=RESET_LOW;due=millis()+150;}break;
 case RESET_LOW:if(ready()){digitalWrite(PIN_RST,HIGH);job=RESET_HIGH;due=millis()+150;}break;
 case RESET_HIGH:if(ready()){cmd(0x01);job=SW_RESET;due=millis()+150;}break;
 case SW_RESET:if(ready()){registers();job=SLEEP_WAIT;due=millis()+250;}break;
 case SLEEP_WAIT:if(ready()){cmd(0x29);job=DISPLAY_WAIT;due=millis()+100;}break;
 case DISPLAY_WAIT:if(ready()){initialized=true;report("[OK] Init commands sent (no MISO)");startTest(false);}break;
 case COLOR:if(strip()){report("[TX] Frame complete 100%");job=HOLD;due=millis()+900;}else if(row%(H/4)==0){char msg[48];snprintf(msg,sizeof(msg),"[TX] Frame %u%%",unsigned(row)*100/H);report(msg);}break;
 case HOLD:if(ready()){if(++frame<5)startColor();else if(repeat){frame=0;startColor();}else{job=PATTERN;region=0;patternRegion();report("[TX] Test pattern");}}break;
 case PATTERN:if(strip()){if(++region<16)patternRegion();else{job=IDLE;report("[OK] Pattern sent; visually verify LCD (no MISO)");}}break;
 case PROBE:if(ready()){if(probeEdges>=30){busStart();job=IDLE;report("[OK] Probe done; send r");}else{digitalWrite(probePin,(probeEdges++%2)==0?HIGH:LOW);due=millis()+100;}}break;
 }
}
void probe(int pin){cancel(false);initialized=false;lcd.end();const int pins[]={PIN_SCK,PIN_MOSI,PIN_CS,PIN_DC,PIN_RST};for(int p:pins){pinMode(p,OUTPUT);digitalWrite(p,p==PIN_CS?HIGH:LOW);}probePin=pin;probeEdges=0;due=millis();job=PROBE;report("[RUN] GPIO 5 Hz / 3 seconds");}
// Raw transistor control only; never connect GPIO directly to J8.10/11.
void releaseQ2(){if(pwmAttached){ledcDetachPin(PIN_Q2);pwmAttached=false;}pinMode(PIN_Q2,INPUT);q2=-1;pwm=-1;}
void rawQ2(int level){releaseQ2();digitalWrite(PIN_Q2,level);pinMode(PIN_Q2,OUTPUT);q2=level;}
void rawQ4(int level){digitalWrite(PIN_Q4,level);pinMode(PIN_Q4,OUTPUT);q4=level;}
void pwmQ2(int percent){
 if(!pwmAttached){ledcSetup(PWM_CH,1000,8);ledcWrite(PWM_CH,inverted?255:0);ledcAttachPin(PIN_Q2,PWM_CH);pwmAttached=true;}
 pwm=percent;q2=-2;
 unsigned duty=(percent*255+50)/100;
 ledcWrite(PWM_CH,inverted?255-duty:duty);
 Serial.printf("Q2 requested PWM=%d%% inverted=%d\n",percent,inverted);
}

void status(){
 Serial.printf("SPI=%lu Hz MODE=%u MADCTL=%02X PROFILE=%s LCD=%ux%u\n",(unsigned long)hz,mode,madctl,alternate?"alternate":"LUMI",W,H);
 Serial.printf("JOB=%d INIT_SENT=%d REPEAT=%d ROW=%u/%u HEAP=%lu\n",job,initialized,repeat,row,rh,(unsigned long)ESP.getFreeHeap());
 Serial.printf("Q2=%s PWM=%d%% inverted=%d Q4=%s (commanded states)\n",q2==-2?"PWM":q2==-1?"HI-Z":q2?"HIGH":"LOW",pwm,inverted,q4==-1?"HI-Z":q4?"HIGH":"LOW");
 Serial.printf("GPIO8 RESET=%d GPIO9 DC=%d GPIO10 CS=%d GPIO11 MOSI=%d GPIO12 SCK=%d\n",digitalRead(8),digitalRead(9),digitalRead(10),digitalRead(11),digitalRead(12));
}
void help(){Serial.println(
"=== LUMI LCD DIAGNOSTICS v0.5 ===\n"
"1. LCD: r reset/init | t/test | loop | stop | u0/u1 | on/off | inv0/inv1 | mad XX\n"
"2. SPI: slow=100kHz | 1/5/a/b/c=1/5/10/20/40MHz | m0..m3\n"
"3. GPIO: g8..g12 probe | status | start0/start1 verified Q4 then init\n"
"4. Power: q0/q1/qz | w0/w1/wz | p0..p100 | i invert PWM | z release both\n"
"5. Console: ?/help/menu | history | echo0/echo1 | hb0/hb1 | Ctrl-C stop\n"
"Enter=execute, Backspace=edit, Up/Down=history. Power control raw levels only.");}
void execute(String s){
 s.trim();if(!s.length())return;
 Serial.printf("[RX] %s\n",s.c_str());
 if(s=="?"||s=="help"||s=="menu"){Serial.println("[ACK]");help();return;}
 if(s=="status"){Serial.println("[ACK]");status();return;}
 if(s=="history"){Serial.println("[ACK]");for(unsigned i=0;i<histCount;i++)Serial.println(history[i]);return;}
 if(s=="hb0"||s=="hb1"){heartbeat=s=="hb1";Serial.println("[ACK] Heartbeat updated");return;}
 if(s=="echo0"||s=="echo1"){echo=s=="echo1";Serial.println("[ACK] Echo updated");return;}
 if(s=="stop"){Serial.println("[ACK]");cancel();return;}
 bool freq=s=="slow"||s=="1"||s=="5"||s=="a"||s=="b"||s=="c";
 bool spiMode=s.length()==2&&s[0]=='m'&&s[1]>='0'&&s[1]<='3';
 bool mad=s.startsWith("mad ")&&s.length()==6&&isxdigit(s[4])&&isxdigit(s[5]);
 bool gpio=s=="g8"||s=="g9"||s=="g10"||s=="g11"||s=="g12";
 bool duty=s.startsWith("p")&&s.length()>=2&&s.length()<=4;
 if(duty){for(unsigned i=1;i<s.length();i++)if(!isdigit(s[i]))duty=false;if(s.substring(1).toInt()>100)duty=false;}
 bool known=freq||spiMode||mad||gpio||duty||s=="r"||s=="t"||s=="test"||s=="loop"||s=="u0"||s=="u1"||s=="on"||s=="off"||s=="inv0"||s=="inv1"||s=="start0"||s=="start1"||s=="q0"||s=="q1"||s=="qz"||s=="w0"||s=="w1"||s=="wz"||s=="z"||s=="i";
 if(!known){Serial.println("[ERR] Unknown/invalid command; ? for help");return;}
 Serial.println("[ACK]");cancel(false);
 if(freq){hz=s=="slow"?100000:s=="1"?1000000:s=="5"?5000000:s=="a"?10000000:s=="b"?20000000:40000000;Serial.printf("[OK] SPI=%lu Hz; send r to initialize\n",(unsigned long)hz);}
 else if(spiMode){const uint8_t modes[]={SPI_MODE0,SPI_MODE1,SPI_MODE2,SPI_MODE3};mode=modes[s[1]-'0'];startInit();}
 else if(s=="u0"||s=="u1"){alternate=s=="u1";startInit();}
 else if(mad){madctl=strtoul(s.c_str()+4,nullptr,16);W=(madctl&0x20)?320:240;H=(madctl&0x20)?240:320;startInit();}
 else if(s=="r")startInit();
 else if(s=="t"||s=="test"||s=="loop"){if(!initialized)Serial.println("[WARN] Init not sent; use r first");else startTest(s=="loop");}
 else if(s=="on")cmd(0x29);else if(s=="off")cmd(0x28);else if(s=="inv0")cmd(0x20);else if(s=="inv1")cmd(0x21);
 else if(gpio)probe(s.substring(1).toInt());
 else if(s=="start0"||s=="start1"){rawQ4(s=="start1"?HIGH:LOW);startInit(true);}
 else if(s=="q0"||s=="q1"){rawQ4(s=="q1"?HIGH:LOW);initialized=false;}
 else if(s=="qz"){pinMode(PIN_Q4,INPUT);q4=-1;initialized=false;}
 else if(s=="w0"||s=="w1")rawQ2(s=="w1"?HIGH:LOW);
 else if(s=="wz")releaseQ2();
 else if(s=="z"){releaseQ2();pinMode(PIN_Q4,INPUT);q4=-1;initialized=false;}
 else if(s=="i"){releaseQ2();inverted=!inverted;Serial.printf("[OK] PWM inverted=%d; Q2 released\n",inverted);}
 else if(duty)pwmQ2(s.substring(1).toInt());
}
void remember(const String& s){if(histCount&&history[histCount-1]==s)return;if(histCount==8){for(unsigned i=1;i<8;i++)history[i-1]=history[i];histCount=7;}history[histCount++]=s;}
void serialTick(){
 static bool wasCR=false;
 for(unsigned n=0;n<64&&Serial.available();n++){
  char c=Serial.read();
  if(c==3){line="";overflow=false;esc=0;cancel();continue;}
  if(esc==1){esc=c=='['?2:0;continue;}
  if(esc==2){esc=0;if(c=='A'||c=='B'){if(histCount){if(c=='A')histPos=histPos<0?histCount-1:max(0,histPos-1);else if(histPos>=0&&++histPos>=int(histCount))histPos=-1;line=histPos<0?"":history[histPos];overflow=false;Serial.print("\r\033[2K");prompt();}}continue;}
  if(c==27){esc=1;continue;}
  if(c=='\n'&&wasCR){wasCR=false;continue;}wasCR=c=='\r';
  if(c=='\r'||c=='\n'){Serial.println();String command=line;line="";histPos=-1;if(overflow){Serial.println("[ERR] Line too long");overflow=false;}else if(command.length()){remember(command);execute(command);}prompt();}
  else if(c==8||c==127){if(line.length()){line.remove(line.length()-1);if(echo)Serial.print("\b \b");}}
  else if(c>=32&&c<=126){if(line.length()<64&&!overflow){line+=c;if(echo)Serial.write(c);}else overflow=true;}
 }
}
void setup(){
 pinMode(PIN_Q2,INPUT);pinMode(PIN_Q4,INPUT);Serial.begin(115200);busStart();line.reserve(65);
 Serial.println("\nLUMI LCD TEST v0.5 | Q2/Q4 Hi-Z at boot");
#if defined(LUMI_TARGET_N32R16)
 Serial.println("TARGET N32R16 | OPI flash / OPI PSRAM");
#elif defined(LUMI_TARGET_N16R8)
 Serial.println("TARGET N16R8 | QIO flash / OPI PSRAM");
#else
 Serial.println("TARGET N8R8 | QIO flash / OPI PSRAM");
#endif
 Serial.printf("Flash=%lu bytes PSRAM=%lu bytes\n",(unsigned long)ESP.getFlashChipSize(),(unsigned long)ESP.getPsramSize());
 help();status();Serial.println("Verify LCD power and wiring; send r. No automatic init.");prompt();
}
void loop(){serialTick();tick();if(heartbeat&&millis()-lastHeartbeat>=5000){lastHeartbeat=millis();char msg[80];snprintf(msg,sizeof(msg),"[HB] uptime=%lus job=%d",(unsigned long)(millis()/1000),job);report(msg);}delay(1);}
