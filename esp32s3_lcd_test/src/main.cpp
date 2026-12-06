#include <Arduino.h>
#include <SPI.h>
#include <driver/spi_master.h>
#include <esp_heap_caps.h>
#include <initializer_list>
#include <ctype.h>
#include <stdlib.h>
constexpr int PIN_MOSI=11, PIN_SCK=12, PIN_CS=10, PIN_DC=9, PIN_RST=8;
constexpr int PIN_Q2=13, PIN_Q4=14, PWM_CH=0, PIN_MISO=7;
bool misoEnabled=true;
enum LinkResult { LINK_UNKNOWN, LINK_MATCH, LINK_INCONCLUSIVE, LINK_DISABLED };
LinkResult linkResult=LINK_UNKNOWN;
uint8_t readId[4]={};
char screenLines[9][40]={};
uint32_t lastFrameUs=0, frameStartedUs=0, benchMin=0,benchMax=0;
uint64_t benchTotal=0;
unsigned benchTarget=0,benchDone=0,animationFrame=0;
bool animate=false,overlay=true;
uint32_t frameBytes=0;
uint16_t headerHeight=0;
bool compositeHeaderPhase=false;
uint32_t patternStartedUs=0,lastPatternUs=0;
uint8_t screenScale=1;
bool pwmAttached=false, inverted=true;
uint16_t W=240,H=400,nativeW=240,nativeH=400;
uint8_t controller=1;
const char* controllerNames[]={"LUMI/ILI9341","ILI9327 experimental","ST7789 experimental","ILI9488 experimental"};
uint8_t mode=SPI_MODE0, madctl=0xc0;
void geometry(){W=(madctl&0x20)?nativeH:nativeW;H=(madctl&0x20)?nativeW:nativeH;}
bool alternate=false;
SPIClass lcd(FSPI);
uint32_t hz=40000000,readHz=2000000;
bool dmaWanted=true,dmaActive=false,dmaFault=false,readPhase=false;
spi_device_handle_t writeDev=nullptr,readDev=nullptr;
uint32_t deviceHz=0,deviceReadHz=0;
uint8_t deviceMode=0;
int actualWriteKHz=0,actualReadKHz=0;
constexpr size_t DMA_BYTES=16384, FB_PIXELS=480*480;
uint8_t* dmaBuf[2]={nullptr,nullptr};
uint16_t* fb[2]={nullptr,nullptr};
unsigned fbIndex=0,dmaIndex=0;
bool fbReady=false;
uint32_t renderUs=0,transferUs=0,lastRenderUs=0,lastTransferUs=0;
bool sweep=false;unsigned sweepIndex=0,sweepFrames=3;uint32_t sweepRestore=40000000;
const uint32_t sweepHz[]={1000000,5000000,10000000,20000000,40000000,50000000,60000000,80000000};
bool software=false, transaction=false;
uint8_t csStyle=0, frameStyle=1, pixelFormat=0x55, drawing=0;
uint16_t offsetX=0,offsetY=0;
bool autoBacklight=false;
// v0.6.1 p75 + q1 is the owner-observed working combination.
int startupLowDuty=75;
bool q4ActiveHigh=true, autoStart=true, autoPending=false;
uint32_t autoDue=0;
uint32_t pwmHz=1000;
bool pwmDuringInit=true;
void pwmQ2(int percent);
void rawQ2(int level);void rawQ4(int level);
// CS0: STM32-style command/data bytes individually framed; pixel payload streamed.
 // CS1: command+register parameters together, RAMWR separately.
 // CS2: command+register parameters and RAMWR+payload together.
// IDF owns SPI2 exclusively in DMA mode; Arduino FSPI owns it only in fallback.
bool allocateBuffers(){
 for(unsigned i=0;i<2;i++){
  if(!dmaBuf[i])dmaBuf[i]=(uint8_t*)heap_caps_malloc(DMA_BYTES,MALLOC_CAP_DMA|MALLOC_CAP_INTERNAL);
  if(!fb[i])fb[i]=(uint16_t*)heap_caps_malloc(FB_PIXELS*sizeof(uint16_t),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
 }
 return dmaBuf[0]&&dmaBuf[1]&&fb[0]&&fb[1];
}
void removeDevices(){
 if(writeDev){spi_bus_remove_device(writeDev);writeDev=nullptr;}
 if(readDev){spi_bus_remove_device(readDev);readDev=nullptr;}
 deviceHz=deviceReadHz=0;
}
bool configureDevices(){
 if(writeDev&&readDev&&deviceHz==hz&&deviceReadHz==readHz&&deviceMode==mode)return true;
 removeDevices();spi_device_interface_config_t d{};
 d.mode=mode==SPI_MODE1?1:mode==SPI_MODE2?2:mode==SPI_MODE3?3:0;
 d.spics_io_num=-1;d.queue_size=2;d.clock_speed_hz=hz;
 // No MISO sampling during write-only transfers; permit high TX clock.
 d.flags=SPI_DEVICE_NO_DUMMY;
 if(spi_bus_add_device(SPI2_HOST,&d,&writeDev)!=ESP_OK){removeDevices();return false;}
 d.clock_speed_hz=readHz;d.flags=0;
 if(spi_bus_add_device(SPI2_HOST,&d,&readDev)!=ESP_OK){removeDevices();return false;}
 deviceHz=hz;deviceReadHz=readHz;deviceMode=mode;
 actualWriteKHz=actualReadKHz=0;
 // IDF 4.4 exposes the clock divider calculator, but not a portable measured
 // SCK getter across Arduino releases; actual clock remains unmeasured.
 return true;
}
bool startDma(){
 if(!allocateBuffers())return false;
 spi_bus_config_t b{};b.mosi_io_num=PIN_MOSI;b.miso_io_num=misoEnabled?PIN_MISO:-1;b.sclk_io_num=PIN_SCK;
 b.quadwp_io_num=-1;b.quadhd_io_num=-1;b.max_transfer_sz=DMA_BYTES;
 if(spi_bus_initialize(SPI2_HOST,&b,SPI_DMA_CH_AUTO)!=ESP_OK)return false;
 dmaActive=true;
 if(!configureDevices()){spi_bus_free(SPI2_HOST);dmaActive=false;return false;}
 return true;
}
void stopHardware(){
 if(dmaActive){removeDevices();spi_bus_free(SPI2_HOST);dmaActive=false;}
 else lcd.end();
}
void beginWrite(bool data){
 if(!software){
  if(dmaActive){if(!configureDevices())dmaFault=true;}
  else lcd.beginTransaction(SPISettings(readPhase?readHz:hz,MSBFIRST,mode));
 }
 digitalWrite(PIN_DC,data?HIGH:LOW);digitalWrite(PIN_CS,LOW);transaction=true;
}
void endWrite(){if(!transaction)return;digitalWrite(PIN_CS,HIGH);if(!software&&!dmaActive)lcd.endTransaction();transaction=false;}
uint8_t exchange(uint8_t v){
 if(!dmaActive)return lcd.transfer(v);
 if(dmaFault)return 0;
 spi_transaction_t t{};t.length=8;t.flags=SPI_TRANS_USE_TXDATA;t.tx_data[0]=v;
 if(readPhase)t.flags|=SPI_TRANS_USE_RXDATA;
 if(spi_device_polling_transmit(readPhase?readDev:writeDev,&t)!=ESP_OK){dmaFault=true;return 0;}
 return readPhase?t.rx_data[0]:0;
}
void tx(uint8_t v){
 if(!software){exchange(v);return;}
 const bool idle=(mode==SPI_MODE2||mode==SPI_MODE3), phase=(mode==SPI_MODE1||mode==SPI_MODE3);
 const unsigned us=(500000UL+hz-1)/hz;
 for(int i=7;i>=0;--i){
  if(!phase){digitalWrite(PIN_MOSI,(v>>i)&1);delayMicroseconds(us);digitalWrite(PIN_SCK,!idle);delayMicroseconds(us);digitalWrite(PIN_SCK,idle);}
  else{digitalWrite(PIN_SCK,!idle);digitalWrite(PIN_MOSI,(v>>i)&1);delayMicroseconds(us);digitalWrite(PIN_SCK,idle);delayMicroseconds(us);}
 }
}
void cmd(uint8_t c){beginWrite(false);tx(c);endWrite();}
void data8(uint8_t v){beginWrite(true);tx(v);endWrite();}
void reg(uint8_t c,std::initializer_list<uint8_t> bytes){
 if(csStyle==0){cmd(c);for(auto v:bytes)data8(v);}
 else{beginWrite(false);tx(c);digitalWrite(PIN_DC,HIGH);for(auto v:bytes)tx(v);endWrite();}
}
void window(uint16_t x,uint16_t y,uint16_t w,uint16_t h){
 x+=offsetX;y+=offsetY;uint16_t x1=x+w-1,y1=y+h-1;
 reg(0x2a,{uint8_t(x>>8),uint8_t(x),uint8_t(x1>>8),uint8_t(x1)});
 reg(0x2b,{uint8_t(y>>8),uint8_t(y),uint8_t(y1>>8),uint8_t(y1)});
}
void ramStart(uint16_t x,uint16_t y,uint16_t w,uint16_t h){
 window(x,y,w,h);
 if(csStyle==2){beginWrite(false);tx(0x2c);digitalWrite(PIN_DC,HIGH);}
 else{cmd(0x2c);beginWrite(true);}
}
// Cooperative jobs: bounded payload chunks. Continuous rectangle mode keeps CS asserted between ticks.
enum Job { IDLE, POWER_WAIT, RESET_LOW, RESET_HIGH, SW_RESET, SLEEP_WAIT, CLEAR, DISPLAY_WAIT, COLOR, HOLD, PATTERN, PROBE };
Job job=IDLE;
uint32_t due=0, lastHeartbeat=0;
bool repeat=false, heartbeat=false, initialized=false;
int q2=-1,q4=-1,pwm=-1, probePin=-1, probeEdges=0;
unsigned frame=0, region=0;
uint16_t rx=0,ry=0,rw=0,rh=0,rc=0,row=0,col=0;
const uint16_t colors[]={0xf800,0x07e0,0x001f,0xffff,0x0000,0xffe0,0xf81f,0x07ff};
const char* names[]={"RED","GREEN","BLUE","WHITE","BLACK"};
String line, history[8]; unsigned histCount=0; int histPos=-1, esc=0;
bool echo=true, overflow=false;
void prompt(){Serial.print("lumi> ");if(echo)Serial.print(line);}
void report(const char* msg){Serial.print("\r\n");Serial.println(msg);prompt();}
bool ready(){return int32_t(millis()-due)>=0;}
void busStart(){pinMode(PIN_CS,OUTPUT);digitalWrite(PIN_CS,HIGH);pinMode(PIN_DC,OUTPUT);digitalWrite(PIN_DC,HIGH);pinMode(PIN_RST,OUTPUT);digitalWrite(PIN_RST,HIGH);
 if(software){pinMode(PIN_SCK,OUTPUT);pinMode(PIN_MOSI,OUTPUT);digitalWrite(PIN_SCK,mode==SPI_MODE2||mode==SPI_MODE3);}
 else {dmaFault=false;if(!dmaWanted||!startDma()){dmaActive=false;lcd.begin(PIN_SCK,misoEnabled?PIN_MISO:-1,PIN_MOSI,PIN_CS);if(dmaWanted)Serial.println("[WARN] DMA unavailable; Arduino SPI fallback");}}
 if(!misoEnabled||software)pinMode(PIN_MISO,INPUT);
}
void setBus(bool soft){linkResult=LINK_UNKNOWN;endWrite();if(!software)stopHardware();software=soft;busStart();}
void cancel(bool announce=true){
 endWrite();autoBacklight=false;autoPending=false;animate=false;benchTarget=0;if(sweep){hz=sweepRestore;sweep=false;}fbReady=false;
 if(job==PROBE){busStart();initialized=false;}
 if(job>=POWER_WAIT&&job<=DISPLAY_WAIT){digitalWrite(PIN_RST,HIGH);initialized=false;}
 job=IDLE;repeat=false;compositeHeaderPhase=false;digitalWrite(PIN_CS,HIGH);
 if(announce)report("[OK] Job stopped; Q2/Q4 unchanged");
}
void area(uint16_t x,uint16_t y,uint16_t w,uint16_t h,uint16_t c){endWrite();rx=x;ry=y;rw=w;rh=h;rc=c;row=col=0;fbReady=false;}
// Compact 5x7 uppercase diagnostic font, rendered directly into the streamed raster.
const char glyphChars[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-/ .";
const uint8_t glyphs[][5]={
 {0x7e,0x11,0x11,0x11,0x7e},{0x7f,0x49,0x49,0x49,0x36},{0x3e,0x41,0x41,0x41,0x22},{0x7f,0x41,0x41,0x22,0x1c},{0x7f,0x49,0x49,0x49,0x41},{0x7f,9,9,9,1},{0x3e,0x41,0x49,0x49,0x7a},{0x7f,8,8,8,0x7f},{0,0x41,0x7f,0x41,0},{0x20,0x40,0x41,0x3f,1},{0x7f,8,0x14,0x22,0x41},{0x7f,0x40,0x40,0x40,0x40},{0x7f,2,0x0c,2,0x7f},{0x7f,4,8,0x10,0x7f},{0x3e,0x41,0x41,0x41,0x3e},{0x7f,9,9,9,6},{0x3e,0x41,0x51,0x21,0x5e},{0x7f,9,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},{1,1,0x7f,1,1},{0x3f,0x40,0x40,0x40,0x3f},{0x1f,0x20,0x40,0x20,0x1f},{0x7f,0x20,0x18,0x20,0x7f},{0x63,0x14,8,0x14,0x63},{3,4,0x78,4,3},{0x61,0x51,0x49,0x45,0x43},
 {0x3e,0x51,0x49,0x45,0x3e},{0,0x42,0x7f,0x40,0},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4b,0x31},{0x18,0x14,0x12,0x7f,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3c,0x4a,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1e},
 {0,0x36,0x36,0,0},{8,8,8,8,8},{0x20,0x10,8,4,2},{0,0,0,0,0},{0,0x60,0x60,0,0}};
const char* linkText(){return linkResult==LINK_MATCH?"MATCH":linkResult==LINK_INCONCLUSIVE?"UNVERIFIED":linkResult==LINK_DISABLED?"OFF":"NOT TESTED";}
void readReg(uint8_t code,uint8_t* out,unsigned n){
 readPhase=true;beginWrite(false);tx(code);digitalWrite(PIN_DC,HIGH);
 for(unsigned i=0;i<n;i++)out[i]=exchange(0);endWrite();readPhase=false;
}
void checkLink(){
 linkResult=LINK_UNKNOWN;memset(readId,0,sizeof(readId));
 if(!misoEnabled||software){linkResult=LINK_DISABLED;return;}
 uint8_t a[2],b[2],c[2],d[2];
 readReg(0xd3,readId,4);readReg(0x0b,a,2);readReg(0x0c,b,2);
 readReg(0x0b,c,2);readReg(0x0c,d,2);
 // DCS readback uses a dummy byte; only matching repeated expected values
 // counts as evidence, not merely nonzero traffic or a floating GPIO.
 linkResult=(a[1]==madctl&&c[1]==madctl&&b[1]==pixelFormat&&d[1]==pixelFormat)?LINK_MATCH:LINK_INCONCLUSIVE;
 Serial.printf("[LINK] MISO GPIO7 %s; MADCTL %02X/%02X expected %02X; COLMOD %02X/%02X expected %02X; ID %02X %02X %02X %02X\n",linkText(),a[1],c[1],madctl,b[1],d[1],pixelFormat,readId[0],readId[1],readId[2],readId[3]);
}
const char* shortController(){return controller==0?"ILI9341":controller==1?"ILI9327":controller==2?"ST7789":"ILI9488";}
void prepareHeader(){
 // Fit long status lines on 240 px; use short labels and two-digit fractional FPS.
 screenScale=(W>=240&&H>=240)?2:1;
 headerHeight=min(unsigned(H/2),unsigned(4+9*9*screenScale));
 snprintf(screenLines[0],40,"LUMI V0.6.8");
 snprintf(screenLines[1],40,"%s %uX%u",shortController(),W,H);
 snprintf(screenLines[2],40,"MISO7: %s",linkText());
 snprintf(screenLines[3],40,"MOSI11: %s",linkResult==LINK_MATCH?"MATCH":"TX ONLY");
 snprintf(screenLines[4],40,"ID %02X %02X %02X %02X",readId[0],readId[1],readId[2],readId[3]);
 if(lastFrameUs)snprintf(screenLines[5],40,"TX FPS: %.2f",1000000.0/lastFrameUs);else snprintf(screenLines[5],40,"TX FPS: --");
 snprintf(screenLines[6],40,"%s %lu KHZ",dmaActive?"DMA":"SPI",(unsigned long)(hz/1000));
 snprintf(screenLines[7],40,"CPU %.0f TX %.0f MS",lastRenderUs/1000.0,lastTransferUs/1000.0);
 if(benchDone)snprintf(screenLines[8],40,"BENCH %u: %.2f FPS",benchDone,1000000.0*benchDone/benchTotal);
 else snprintf(screenLines[8],40,"BENCH: READY");
}
// Header and test pattern use non-overlapping address windows. No full-screen
// color fill is issued while the overlay is enabled.
void beginPattern(){
 compositeHeaderPhase=false;job=PATTERN;drawing=8;region=15;
 uint16_t top=overlay?headerHeight:0;
 area(0,top,W,H-top,0);patternStartedUs=micros();
}
void nextComposite(){
 prepareHeader();renderUs=transferUs=0;frameBytes=uint32_t(W)*H*(pixelFormat==0x66?3:2);frameStartedUs=micros();
 if(overlay){compositeHeaderPhase=true;job=PATTERN;drawing=9;region=15;area(0,0,W,headerHeight,0);}
 else beginPattern();
}
void diagnosticScreen(){
 checkLink();nextComposite();
}
void completeComposite(){
 lastPatternUs=micros()-patternStartedUs;lastRenderUs=renderUs;lastTransferUs=transferUs;
 lastFrameUs=micros()-frameStartedUs;if(!lastFrameUs)lastFrameUs=1;
 Serial.printf("[FPS] %.3f FPS | %.2f ms | %.2f KiB/s | %lu pixel bytes | pattern %.2f ms\n",1000000.0/lastFrameUs,lastFrameUs/1000.0,frameBytes*1000000.0/lastFrameUs/1024.0,(unsigned long)frameBytes,lastPatternUs/1000.0);
 if(benchTarget){
  ++benchDone;benchTotal+=lastFrameUs;
  if(benchDone==1||lastFrameUs<benchMin)benchMin=lastFrameUs;
  if(lastFrameUs>benchMax)benchMax=lastFrameUs;
  if(benchDone>=benchTarget){
   Serial.printf("[BENCH] frames=%u avg=%.3f FPS avg_ms=%.2f min_ms=%.2f max_ms=%.2f payload=%.2f KiB/s\n",benchDone,1000000.0*benchDone/benchTotal,benchTotal/1000.0/benchDone,benchMin/1000.0,benchMax/1000.0,frameBytes*1000000.0*benchDone/benchTotal/1024.0);
   if(sweep&&++sweepIndex<sizeof(sweepHz)/sizeof(sweepHz[0])){hz=sweepHz[sweepIndex];benchDone=0;benchTotal=0;benchMin=benchMax=0;benchTarget=sweepFrames;Serial.printf("[SWEEP] requested %lu Hz\n",(unsigned long)hz);nextComposite();return;}
   if(sweep){hz=sweepRestore;sweep=false;Serial.println("[SWEEP] complete; restored clock");}
   benchTarget=0;animate=false;
  }
 }
 if(animate||benchTarget){++animationFrame;nextComposite();}
 else if(overlay){prepareHeader();compositeHeaderPhase=false;job=PATTERN;drawing=9;region=15;area(0,0,W,headerHeight,0);}
 else job=IDLE;
}
uint16_t diagnosticPixel(uint16_t x,uint16_t y){
 if(x<4||y<4)return 0;
 unsigned xx=(x-4)/screenScale,yy=(y-4)/screenScale;
 unsigned lineNo=yy/9,idx=xx/6;
 if(lineNo>=9||idx>=strlen(screenLines[lineNo])||xx%6>=5||yy%9>=7)return 0;
 const char* p=strchr(glyphChars,screenLines[lineNo][idx]);
 if(!p||!(glyphs[p-glyphChars][xx%6]&(1U<<(yy%9))))return 0;
 return lineNo==2||lineNo==3?(linkResult==LINK_MATCH?0x07e0:0xffe0):0xffff;
}
uint16_t pixel(uint16_t x,uint16_t y){
 if(job!=PATTERN||drawing==0)return rc;
 if(drawing==1)return (x%20==0||y%20==0)?0xffff:0;
 if(drawing==2)return colors[min(4U,unsigned(y-ry)*5/rh)];
 if(drawing==9)return diagnosticPixel(x,y);
 if(drawing==8){
  unsigned top=overlay?headerHeight:0;
  if(y<top)return diagnosticPixel(x,y);
  unsigned py=y-top,ph=H-top;
  if(x==0||x==W-1||py==0||y==H-1)return 0xffff;
  if(py<ph/2)return colors[min(7U,unsigned(x)*8/W)];
  if(py<3*ph/4){unsigned v=unsigned(x)*255/(W-1);return ((v>>3)<<11)|((v>>2)<<5)|(v>>3);}
  return ((x/16+py/16+animationFrame)%2)?0xffff:0x001f;
 }
 if(drawing==6)return colors[min(4U,unsigned(x)*5/W)];
 if(drawing==7)return (x==0||y==ry||x==W-1||y==H-1)?0xffff:((x%16==0||y%16==0)?0x07e0:0);
 if(drawing==3){unsigned v=unsigned(x)*255/(W-1);return ((v>>3)<<11)|((v>>2)<<5)|(v>>3);}
 if(drawing==4)return (x%20<2||y%20<2)?0xffff:((x/20+y/20)%2?0xf800:0x001f);
 return colors[min(7U,unsigned(x)*8/W)];
}
// Render a complete dirty rectangle into alternating PSRAM buffers.
 // DMA uses only aligned internal SRAM staging buffers; no direct PSRAM DMA.
bool dmaStrip(){
 if(dmaFault)return false;
 if(!fbReady){
  uint32_t t=micros();fbIndex^=1;
  for(unsigned y=0;y<rh;y++)for(unsigned x=0;x<rw;x++)fb[fbIndex][y*rw+x]=pixel(rx+x,ry+y);
  renderUs+=micros()-t;fbReady=true;
 }
 if(row>=rh){endWrite();return true;}
 if(!transaction){if(frameStyle==2)ramStart(rx,ry+row,rw,1);else ramStart(rx,ry,rw,rh);}
 if(dmaFault)return false;
 unsigned bpp=pixelFormat==0x66?3:2;
 unsigned at=unsigned(row)*rw+col,remaining=unsigned(rw)*rh-at;
 if(frameStyle==2)remaining=rw-col;
 unsigned count=min(remaining,unsigned(DMA_BYTES/bpp));
 uint32_t t=micros();uint8_t* buf=dmaBuf[dmaIndex^=1];
 for(unsigned i=0,j=0;i<count;i++){
  uint16_t c=fb[fbIndex][at+i];
  if(bpp==3){buf[j++]=(c>>8)&0xf8;buf[j++]=(c>>3)&0xfc;buf[j++]=(c<<3)&0xf8;}
  else{buf[j++]=c>>8;buf[j++]=c;}
 }
 renderUs+=micros()-t;t=micros();
 spi_transaction_t tr{};tr.length=count*bpp*8;tr.tx_buffer=buf;
 if(spi_device_transmit(writeDev,&tr)!=ESP_OK){dmaFault=true;return false;}
 transferUs+=micros()-t;
 at+=count;row=at/rw;col=at%rw;
 if(frameStyle==2||row>=rh)endWrite();
 return row>=rh;
}
bool strip(){
 if(dmaActive&&!software)return dmaStrip();
 if(row>=rh){endWrite();return true;}
 if(!transaction){
  if(frameStyle==2)ramStart(rx+col,ry+row,rw-col,1);
  else ramStart(rx,ry,rw,rh);
 }
 unsigned count=min(unsigned(rw-col),software?16U:128U);
 uint8_t buf[384];unsigned n=0;
 for(unsigned i=0;i<count;i++){
  uint16_t c=pixel(rx+col+i,ry+row);
  if(pixelFormat==0x66){buf[n++]=(c>>8)&0xf8;buf[n++]=(c>>3)&0xfc;buf[n++]=(c<<3)&0xf8;}
  else{buf[n++]=c>>8;buf[n++]=c;}
 }
 if(software){for(unsigned i=0;i<n;i++)tx(buf[i]);}else lcd.writeBytes(buf,n);
 col+=count;if(col==rw){col=0;++row;if(frameStyle==2)endWrite();}
 if(row>=rh){endWrite();return true;}return false;
}
void startColor(){job=COLOR;drawing=0;uint16_t top=overlay?headerHeight:0;area(0,top,W,H-top,colors[frame]);char msg[80];snprintf(msg,sizeof(msg),"[TX] %s @ %lu Hz",names[frame],(unsigned long)hz);report(msg);}
void startTest(bool continuous){cancel(false);repeat=continuous;frame=0;startColor();}
void startInit(bool powerWait=false,bool powerBacklight=false){cancel(false);headerHeight=0;linkResult=LINK_UNKNOWN;lastFrameUs=0;benchDone=0;benchTotal=0;autoBacklight=powerBacklight;initialized=false;job=powerWait?POWER_WAIT:RESET_LOW;due=millis()+(powerWait?300:(alternate?150:50));if(!powerWait)digitalWrite(PIN_RST,LOW);report("[RUN] LCD reset/init");}
void registers(){
 // Conservative DCS-only experimental profiles: no guessed vendor power voltages.
 if(controller!=0){reg(0x36,{madctl});reg(0x3a,{pixelFormat});cmd(0x11);return;}
 if(alternate){reg(0xcf,{0x00,0xc1,0x30});reg(0xed,{0x64,0x03,0x12,0x81});reg(0xe8,{0x85,0x00,0x78});reg(0xcb,{0x39,0x2c,0x00,0x34,0x02});reg(0xf7,{0x20});reg(0xea,{0,0});reg(0xc0,{0x23});reg(0xc1,{0x10});reg(0xc5,{0x3e,0x28});reg(0xc7,{0x86});reg(0xb1,{0x00,0x18});reg(0xb6,{0x08,0x82,0x27});reg(0xf2,{0});reg(0x26,{1});}else{
 reg(0xcb,{0x39,0x2c,0x00,0x34,0x02});reg(0xcf,{0x00,0xc1,0x30});reg(0xe8,{0x85,0x00,0x78});reg(0xea,{0x00,0x00});reg(0xed,{0x64,0x03,0x12,0x81});reg(0xf7,{0x20});
 reg(0xc0,{0x23});reg(0xc1,{0x10});reg(0xc5,{0x3e,0x28});reg(0xc7,{0x86});reg(0x36,{madctl});reg(0x3a,{pixelFormat});reg(0xb1,{0x00,0x18});reg(0xb6,{0x08,0x82,0x27});reg(0xf2,{0x00});reg(0x26,{0x01});
 reg(0xe0,{0x0f,0x31,0x2b,0x0c,0x0e,0x08,0x4e,0xf1,0x37,0x07,0x10,0x03,0x0e,0x09,0x00});
 reg(0xe1,{0x00,0x0e,0x14,0x03,0x11,0x07,0x31,0xc1,0x48,0x08,0x0f,0x0c,0x31,0x36,0x0f});
 }
 if(alternate){reg(0x36,{madctl});reg(0x3a,{pixelFormat});}cmd(0x11);
}
void patternRegion(){
 if(drawing||frameStyle==0){if(!drawing)drawing=5;area(0,0,W,H,0);return;}
 if(region<8){uint16_t x=unsigned(region)*W/8,end=unsigned(region+1)*W/8;area(x,0,end-x,H,colors[region]);}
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
 case POWER_WAIT:if(ready()){digitalWrite(PIN_RST,LOW);job=RESET_LOW;due=millis()+(alternate?150:50);}break;
 case RESET_LOW:if(ready()){digitalWrite(PIN_RST,HIGH);job=RESET_HIGH;due=millis()+(alternate?150:50);}break;
 case RESET_HIGH:if(ready()){cmd(0x01);job=SW_RESET;due=millis()+(alternate?150:50);}break;
 case SW_RESET:if(ready()){registers();job=SLEEP_WAIT;due=millis()+((alternate||controller)?250:50);}break;
 case SLEEP_WAIT:if(ready()){job=CLEAR;area(0,0,W,H,0);report("[TX] GRAM black before Display ON");}break;
 case CLEAR:if(strip()){cmd(0x29);job=DISPLAY_WAIT;due=millis()+100;}break;
 case DISPLAY_WAIT:if(ready()){initialized=true;if(autoBacklight&&!pwmDuringInit)pwmQ2(inverted?startupLowDuty:100-startupLowDuty);report("[OK] Init commands sent");diagnosticScreen();}break;
 case COLOR:if(strip()){report("[TX] Frame complete 100%");job=HOLD;due=millis()+900;}else if(col==0&&row>0&&row%(H/4)==0){char msg[48];snprintf(msg,sizeof(msg),"[TX] Frame %u%%",unsigned(row)*100/H);report(msg);}break;
 case HOLD:if(ready()){if(++frame<5)startColor();else if(repeat){frame=0;startColor();}else{nextComposite();report("[TX] Test pattern");}}break;
 case PATTERN:if(strip()){if(drawing==9&&compositeHeaderPhase){beginPattern();break;}if(drawing==8){completeComposite();break;}if(!drawing&&++region<16)patternRegion();else{job=IDLE;report("[OK] Raster sent; visually verify LCD");}}break;
 case PROBE:if(ready()){if(probeEdges>=30){busStart();job=IDLE;report("[OK] Probe done; send r");}else{digitalWrite(probePin,(probeEdges++%2)==0?HIGH:LOW);due=millis()+100;}}break;
 }
}
void probe(int pin){cancel(false);initialized=false;if(!software)stopHardware();const int pins[]={PIN_SCK,PIN_MOSI,PIN_CS,PIN_DC,PIN_RST};for(int p:pins){pinMode(p,OUTPUT);digitalWrite(p,p==PIN_CS?HIGH:LOW);}probePin=pin;probeEdges=0;due=millis();job=PROBE;report("[RUN] GPIO 5 Hz / 3 seconds");}
// Raw transistor control only; never connect GPIO directly to J8.10/11.
void releaseQ2(){if(pwmAttached){ledcDetachPin(PIN_Q2);pwmAttached=false;}pinMode(PIN_Q2,INPUT);q2=-1;pwm=-1;}
void rawQ2(int level){releaseQ2();digitalWrite(PIN_Q2,level);pinMode(PIN_Q2,OUTPUT);q2=level;}
void rawQ4(int level){digitalWrite(PIN_Q4,level);pinMode(PIN_Q4,OUTPUT);q4=level;}
void pwmQ2(int percent){
 if(!pwmAttached){ledcSetup(PWM_CH,pwmHz,8);ledcWrite(PWM_CH,inverted?255:0);ledcAttachPin(PIN_Q2,PWM_CH);pwmAttached=true;}
 pwm=percent;q2=-2;
 unsigned duty=(percent*255+50)/100;
 ledcWrite(PWM_CH,inverted?255-duty:duty);
 Serial.printf("[OK] Q2 PWM request=%d%% HIGH=%u/255 LOW=%u/255 freq=%lu Hz inverted=%d\n",percent,inverted?255-duty:duty,inverted?duty:255-duty,(unsigned long)pwmHz,inverted);
}

void powerOn(){
 cancel(false);
 // Preserve verified physical waveform; PWM is established before Q4 is asserted.
 if(pwmDuringInit)pwmQ2(inverted?startupLowDuty:100-startupLowDuty);
 else rawQ2(inverted?HIGH:LOW);
 rawQ4(q4ActiveHigh?HIGH:LOW);
 Serial.printf("[RUN] Power: Q4=%s startup LOW=%d%%\n",q4ActiveHigh?"HIGH":"LOW",startupLowDuty);
 startInit(true,true);
}
void powerOff(){
 cancel(false);rawQ2(inverted?HIGH:LOW);rawQ4(q4ActiveHigh?LOW:HIGH);initialized=false;
 Serial.println("[OK] Power inactive (commanded levels only)");
}
void factorySettings(){
 cancel(false);releaseQ2();pinMode(PIN_Q4,INPUT);q4=-1;initialized=false;
 hz=40000000;readHz=2000000;dmaWanted=true;mode=SPI_MODE0;misoEnabled=true;setBus(false);nativeW=240;nativeH=400;madctl=0xc0;geometry();
 controller=1;alternate=false;csStyle=0;frameStyle=1;pixelFormat=0x55;offsetX=offsetY=0;
 startupLowDuty=75;inverted=true;q4ActiveHigh=true;pwmHz=1000;pwmDuringInit=true;autoStart=true;heartbeat=false;overlay=true;lastFrameUs=0;benchDone=0;benchTotal=0;
 Serial.println("[OK] RAM defaults restored; Q2/Q4 Hi-Z; send power");
}
void status(){
 Serial.printf("DMA=%d PSRAM buffers=%d READ=%lu Hz; SCK requested (not measured)\n",dmaActive,fb[0]&&fb[1],(unsigned long)readHz);
 Serial.printf("SPI=%lu Hz MODE=%u MADCTL=%02X PROFILE=%s LCD=%ux%u\n",(unsigned long)hz,mode,madctl,alternate?"alternate":"LUMI",W,H);
 Serial.printf("MISO GPIO7: %s; last test=%s; MOSI GPIO11: %s\n",misoEnabled?"enabled":"disabled",linkText(),linkResult==LINK_MATCH?"register match":"TX only");
 if(lastFrameUs)Serial.printf("LAST COMPOSITE FPS=%.3f FRAME_MS=%.2f\n",1000000.0/lastFrameUs,lastFrameUs/1000.0);
 Serial.printf("CONTROLLER=%s NATIVE=%ux%u (configured, not detected)\n",controllerNames[controller],nativeW,nativeH);
 Serial.printf("BUS=%s CS=%u FRAME=%u PIXEL=%02X OFFSET=%u,%u\n",software?"SOFT":"HW",csStyle,frameStyle,pixelFormat,offsetX,offsetY);
 Serial.printf("JOB=%d INIT_SENT=%d REPEAT=%d ROW=%u/%u HEAP=%lu\n",job,initialized,repeat,row,rh,(unsigned long)ESP.getFreeHeap());
 Serial.printf("Q2=%s PWM=%d%% inverted=%d Q4=%s (commanded states)\n",q2==-2?"PWM":q2==-1?"HI-Z":q2?"HIGH":"LOW",pwm,inverted,q4==-1?"HI-Z":q4?"HIGH":"LOW");
 Serial.printf("POWER startup LOW=%d%% PWM=%lu Hz timing=%s Q2_ACTIVE=%s Q4_ACTIVE=%s AUTOSTART=%d pending=%d\n",startupLowDuty,(unsigned long)pwmHz,pwmDuringInit?"before reset":"after init",inverted?"LOW":"HIGH",q4ActiveHigh?"HIGH":"LOW",autoStart,autoPending);
 Serial.printf("GPIO8 RESET=%d GPIO9 DC=%d GPIO10 CS=%d GPIO11 MOSI=%d GPIO12 SCK=%d\n",digitalRead(8),digitalRead(9),digitalRead(10),digitalRead(11),digitalRead(12));
}
void help(){Serial.println(
"=== LUMI LCD DIAGNOSTICS v0.6.8 ===\n"
"1. LCD: r reset/init | t/test | loop | stop | u0/u1 | on/off | inv0/inv1 | mad XX\n"
"2. SPI: slow=100kHz | 1/5/a/b/c=1/5/10/20/40MHz | m0..m3\n"
"3. GPIO: g8..g12 probe | status | start0/start1 verified Q4 then init\n"
"4. Power: q0/q1/qz | w0/w1/wz | p0..p100 | i invert PWM | z release both\n"
"5. Bus: hw/soft | cs0/1/2 | frame0/1/2 | fmt565/fmt666 | offset X Y | legacy\n"
"6. Patterns: grid/zones/gradient/checker/bars | fill RRGGBB | raw XX [YY ...] | power\n"
"7. PWM: high N | low N | bootlow N | pwmhz N | before/after | power (default LOW 75%, HIGH 25%)\n"
"8. Config: q2low/q2high | q4low/q4high | auto0/auto1 | factory | poweroff\n"
"9. Geometry: res W H | rot 0/90/180/270 | profile ili9341/ili9327/st7789/ili9488 | columns | bounds | rect X Y W H\n"
"10. Brightness: brightness N (also sets RAM startup duty)\n"
"11. Readback: miso1/miso0 | read XX N | id | diag (verified SDO only, hardware SPI)\n"
"12. Performance: bench [N] | fps | animate | overlay0/overlay1 | diag\n"
"13. DMA: dma0/dma1 | spi MHz | readhz Hz | benchall | stats\n"
"14. Console: ?/help/menu | history | echo0/echo1 | hb0/hb1 | Ctrl-C stop\n"
"Enter=execute, Backspace=edit, Up/Down=history. Default Q2 LOW-active, Q4 HIGH-active; settings are volatile.");}
bool hexByte(const String& t){return t.length()==2&&isxdigit(t[0])&&isxdigit(t[1]);}
void execute(String s){
 s.trim();if(!s.length())return;
 Serial.printf("[RX] %s\n",s.c_str());
 if(s=="?"||s=="help"||s=="menu"){Serial.println("[ACK]");help();return;}
 if(s=="status"){Serial.println("[ACK]");status();return;}
 if(s=="history"){Serial.println("[ACK]");for(unsigned i=0;i<histCount;i++)Serial.println(history[i]);return;}
 if(s=="hb0"||s=="hb1"){heartbeat=s=="hb1";Serial.println("[ACK] Heartbeat updated");return;}
 if(s=="echo0"||s=="echo1"){echo=s=="echo1";Serial.println("[ACK] Echo updated");return;}
 if(s=="stop"){Serial.println("[ACK]");cancel();return;}
 if(s=="save"){Serial.println("[INFO] Persistence removed; edit source defaults and rebuild");return;}
 if(s=="factory"){factorySettings();return;}
 if(s=="auto0"||s=="auto1"){autoStart=s=="auto1";autoPending=false;Serial.println("[ACK] Autostart updated; RAM only");return;}
 if(s=="poweroff"){powerOff();return;}
 if(s=="q2low"||s=="q2high"){cancel(false);releaseQ2();inverted=s=="q2low";Serial.println("[ACK] Q2 polarity updated; Q2 Hi-Z; RAM only");return;}
 if(s=="q4low"||s=="q4high"){cancel(false);pinMode(PIN_Q4,INPUT);q4=-1;initialized=false;q4ActiveHigh=s=="q4high";Serial.println("[ACK] Q4 polarity updated; Q4 Hi-Z; RAM only");return;}
 if(s=="stats"){status();Serial.printf("Render/pack %.2f ms DMA wait %.2f ms PSRAM free %lu\n",lastRenderUs/1000.0,lastTransferUs/1000.0,(unsigned long)ESP.getFreePsram());return;}
 if(s=="dma0"||s=="dma1"){cancel(false);dmaWanted=s=="dma1";setBus(false);initialized=false;Serial.println("[OK] Bus changed; send r");return;}
 if(s.startsWith("spi ")||s.startsWith("readhz ")){unsigned v;char extra;bool rd=s.startsWith("readhz ");if(sscanf(s.c_str()+(rd?7:4),"%u %c",&v,&extra)!=1||(rd?(v<100000||v>10000000):(v<1||v>80))){Serial.println("[ERR] spi 1..80 MHz / readhz 100000..10000000");return;}cancel(false);if(rd)readHz=v;else hz=v*1000000UL;Serial.println("[OK] Requested clock updated");return;}
 if(s=="benchall"){if(!initialized||software){Serial.println("[ERR] Initialize hardware SPI first");return;}cancel(false);sweep=true;sweepRestore=hz;sweepIndex=0;hz=sweepHz[0];benchTarget=sweepFrames;benchDone=0;benchTotal=0;benchMin=benchMax=0;Serial.println("[SWEEP] experimental clocks through 80 MHz; stop cancels");nextComposite();return;}
 if(s=="fps"){if(lastFrameUs)Serial.printf("[FPS] last full composite %.3f FPS, %.2f ms\n",1000000.0/lastFrameUs,lastFrameUs/1000.0);else Serial.println("[INFO] No full composite measured");return;}
 if(s=="overlay0"||s=="overlay1"){cancel(false);overlay=s=="overlay1";if(initialized)nextComposite();return;}
 if(s=="animate"||s=="bench"||s.startsWith("bench ")){
  if(!initialized){Serial.println("[WARN] Init not sent; use r");return;}
  unsigned n=5;char extra;
  if(s.startsWith("bench ")&&(sscanf(s.c_str()+6,"%u %c",&n,&extra)!=1||n<1||n>100)){Serial.println("[ERR] bench N (1..100)");return;}
  cancel(false);benchDone=0;benchTotal=0;benchMin=benchMax=0;animate=s=="animate";benchTarget=animate?0:n;
  Serial.printf("[RUN] %s at %lu Hz\n",animate?"animation":"benchmark",(unsigned long)hz);nextComposite();return;
 }
 if(s=="diag"){cancel(false);diagnosticScreen();return;}
 if(s=="miso1"||s=="miso0"){
  cancel(false);misoEnabled=s=="miso1";linkResult=LINK_UNKNOWN;setBus(false);initialized=false;
  Serial.println(misoEnabled?"[OK] GPIO7 MISO enabled; verify LCD SDO, send r":"[OK] MISO disabled");return;
 }
 if(s=="id"||s.startsWith("read ")){
  if(!misoEnabled||software){Serial.println("[ERR] Enable verified SDO with miso1; hardware SPI required");return;}
  unsigned code=0xd3,count=4;char extra;
  if(s!="id"&&(sscanf(s.c_str()+5,"%x %u %c",&code,&count,&extra)!=2||code>255||count<1||count>16)){Serial.println("[ERR] read XX N, 1..16 bytes");return;}
  cancel(false);uint8_t bytes[16];readReg(uint8_t(code),bytes,count);
  Serial.printf("[RX] %02X:",code);for(unsigned i=0;i<count;i++)Serial.printf(" %02X",bytes[i]);Serial.println(" (raw incl. possible dummy byte)");return;
 }
 if(s.startsWith("brightness ")){
  String arg=s.substring(11);bool valid=arg.length()>0&&arg.length()<=3;for(unsigned i=0;i<arg.length();i++)if(!isdigit(arg[i]))valid=false;
  int v=arg.toInt();if(!valid||v>100){Serial.println("[ERR] brightness 0..100");return;}
  autoPending=false;startupLowDuty=inverted?v:100-v;pwmQ2(v);Serial.println("[OK] Brightness and startup duty set; RAM only");return;
 }
 if(s.startsWith("res ")||s.startsWith("rot ")||s.startsWith("profile ")){
  uint16_t nw=nativeW,nh=nativeH;uint8_t m=madctl,c=controller,f=pixelFormat;
  if(s.startsWith("res ")){
   int w,h;char extra;if(sscanf(s.c_str()+4,"%d %d %c",&w,&h,&extra)!=2||w<16||w>480||h<16||h>480){Serial.println("[ERR] res W H, each 16..480");return;}
   // res specifies logical dimensions in current orientation.
   nw=(m&0x20)?h:w;nh=(m&0x20)?w:h;
  }else if(s.startsWith("rot ")){
   String v=s.substring(4);if(v=="0")m=controller==1?0xc0:0x48;else if(v=="90")m=controller==1?0x60:0x28;else if(v=="180")m=controller==1?0x00:0x88;else if(v=="270")m=controller==1?0xa0:0xe8;else{Serial.println("[ERR] rot 0/90/180/270");return;}
  }else{
   String v=s.substring(8);
   if(v=="ili9341"){c=0;nw=240;nh=320;f=0x55;}
   else if(v=="ili9327"){c=1;nw=240;nh=400;f=0x55;m=0xc0;}
   else if(v=="st7789"){c=2;nw=240;nh=320;f=0x55;}
   else if(v=="ili9488"){c=3;nw=320;nh=480;f=0x66;}
   else{Serial.println("[ERR] unknown profile");return;}
  }
  unsigned w=(m&0x20)?nh:nw,h=(m&0x20)?nw:nh;
  if(offsetX+w>1024||offsetY+h>1024){Serial.println("[ERR] offset + geometry exceeds diagnostic bounds");return;}
  cancel(false);nativeW=nw;nativeH=nh;madctl=m;controller=c;pixelFormat=f;geometry();initialized=false;
  Serial.printf("[OK] %s logical=%ux%u MADCTL=%02X; send r\n",controllerNames[controller],W,H,madctl);return;
 }
 if(s=="columns"||s=="bounds"||s.startsWith("rect ")){
  int x=0,y=0,w=W,h=H;char extra;
  if(s.startsWith("rect ")&&(sscanf(s.c_str()+5,"%d %d %d %d %c",&x,&y,&w,&h,&extra)!=4||x<0||y<0||x>=W||y>=H||w<=0||h<=0||w>W-x||h>H-y)){Serial.println("[ERR] rect X Y W H outside logical canvas");return;}
  if(!s.startsWith("rect ")&&overlay){y=headerHeight;h=H-y;}else if(s.startsWith("rect ")&&overlay&&y<headerHeight){Serial.println("[ERR] rect overlaps overlay; use overlay0 first");return;}
  cancel(false);drawing=s=="columns"?6:s=="bounds"?7:0;job=PATTERN;region=15;area(x,y,w,h,0xffff);
  Serial.printf("[ACK] GRAM window %u,%u .. %u,%u\n",unsigned(x)+offsetX,unsigned(y)+offsetY,unsigned(x+w-1)+offsetX,unsigned(y+h-1)+offsetY);return;
 }
 if(s=="before"||s=="after"){pwmDuringInit=s=="before";Serial.println("[ACK] Power timing updated for next power command");return;}
 if(s.startsWith("high ")||s.startsWith("low ")||s.startsWith("bootlow ")||s.startsWith("pwmhz ")){
  int split=s.indexOf(' ');String arg=s.substring(split+1);bool valid=arg.length()>0&&arg.length()<=5;for(unsigned i=0;i<arg.length();i++)if(!isdigit(arg[i]))valid=false;
  unsigned v=arg.toInt();bool frequency=s.startsWith("pwmhz ");
  if(!valid||(frequency?(v<100||v>20000):v>100)){Serial.println("[ERR] PWM range 0..100%, frequency 100..20000 Hz");return;}
  Serial.println("[ACK]");
  if(s.startsWith("bootlow ")){startupLowDuty=v;Serial.println("[OK] Startup LOW duty updated");}
  else if(frequency){int saved=pwm;bool active=pwmAttached;if(active)releaseQ2();pwmHz=v;if(active)pwmQ2(saved);Serial.printf("[OK] PWM frequency=%lu Hz\n",(unsigned long)pwmHz);}
  else{unsigned low=s.startsWith("low ")?v:100-v;pwmQ2(inverted?low:100-low);}
  return;
 }
 if(s=="legacy"||s=="hw"||s=="soft"||s=="fmt565"||s=="fmt666"||s=="power"||s=="grid"||s=="zones"||s=="gradient"||s=="checker"||s=="bars"||s=="cs0"||s=="cs1"||s=="cs2"||s=="frame0"||s=="frame1"||s=="frame2"||s.startsWith("offset ")||s.startsWith("raw ")||s.startsWith("fill ")){
  if(s.startsWith("offset ")){int x,y;char extra;if(sscanf(s.c_str()+7,"%d %d %c",&x,&y,&extra)!=2||x<0||y<0||x>1024-W||y>1024-H){Serial.println("[ERR] offset bounds");return;}cancel(false);offsetX=x;offsetY=y;Serial.println("[ACK] Offset set; verify panel limits");return;}
  if(s.startsWith("raw ")){
   uint8_t bytes[21];unsigned n=0;int at=4;
   while(at<int(s.length())){int end=s.indexOf(' ',at);if(end<0)end=s.length();String tok=s.substring(at,end);if(!hexByte(tok)||n>=sizeof(bytes)){Serial.println("[ERR] raw XX [YY ...]");return;}bytes[n++]=strtoul(tok.c_str(),nullptr,16);at=end+1;while(at<int(s.length())&&s[at]==' ')++at;}
   if(!n)return;cancel(false);Serial.println("[ACK] Raw LCD command");if(csStyle==0){cmd(bytes[0]);for(unsigned i=1;i<n;i++)data8(bytes[i]);}else{beginWrite(false);tx(bytes[0]);digitalWrite(PIN_DC,HIGH);for(unsigned i=1;i<n;i++)tx(bytes[i]);endWrite();}return;
  }
  if(s.startsWith("fill ")){String h=s.substring(5);bool valid=h.length()==6;for(unsigned i=0;i<h.length();i++)if(!isxdigit(h[i]))valid=false;if(!valid){Serial.println("[ERR] fill RRGGBB");return;}uint32_t v=strtoul(h.c_str(),nullptr,16);cancel(false);drawing=0;job=PATTERN;region=15;uint16_t top=overlay?headerHeight:0;area(0,top,W,H-top,((v>>8)&0xf800)|((v>>5)&0x07e0)|((v>>3)&0x1f));Serial.println("[ACK] Fill started");return;}
  cancel(false);Serial.println("[ACK]");
  if(s=="legacy"){hz=1000000;mode=SPI_MODE0;setBus(false);csStyle=0;frameStyle=1;pixelFormat=0x55;madctl=0x48;nativeW=240;nativeH=320;controller=0;geometry();offsetX=offsetY=0;alternate=false;initialized=false;Serial.println("[OK] LUMI legacy profile; send r");}
  else if(s=="hw"||s=="soft"){setBus(s=="soft");initialized=false;}
  else if(s.startsWith("cs")){csStyle=s[2]-'0';}
  else if(s.startsWith("frame")){frameStyle=s[5]-'0';}
  else if(s=="fmt565"||s=="fmt666"){pixelFormat=s=="fmt565"?0x55:0x66;reg(0x3a,{pixelFormat});}
  else if(s=="power"){powerOn();}
  else{drawing=s=="grid"?1:s=="zones"?2:s=="gradient"?3:s=="checker"?4:5;job=PATTERN;region=15;uint16_t top=overlay?headerHeight:0;area(0,top,W,H-top,0);}
  return;
 }
 bool freq=s=="slow"||s=="1"||s=="5"||s=="a"||s=="b"||s=="c";
 bool spiMode=s.length()==2&&s[0]=='m'&&s[1]>='0'&&s[1]<='3';
 bool mad=s.startsWith("mad ")&&s.length()==6&&isxdigit(s[4])&&isxdigit(s[5]);
 bool gpio=s=="g8"||s=="g9"||s=="g10"||s=="g11"||s=="g12";
 bool duty=s.startsWith("p")&&s.length()>=2&&s.length()<=4;
 if(duty){for(unsigned i=1;i<s.length();i++)if(!isdigit(s[i]))duty=false;if(s.substring(1).toInt()>100)duty=false;}
 bool known=freq||spiMode||mad||gpio||duty||s=="r"||s=="t"||s=="test"||s=="loop"||s=="u0"||s=="u1"||s=="on"||s=="off"||s=="inv0"||s=="inv1"||s=="start0"||s=="start1"||s=="q0"||s=="q1"||s=="qz"||s=="w0"||s=="w1"||s=="wz"||s=="z"||s=="i";
 if(!known){Serial.println("[ERR] Unknown/invalid command; ? for help");return;}
 Serial.println("[ACK]");
 if(duty){pwmQ2(s.substring(1).toInt());return;}
 if(s=="w0"||s=="w1"){rawQ2(s=="w1"?HIGH:LOW);return;}
 if(s=="wz"){releaseQ2();return;}
 cancel(false);
 if(freq){hz=s=="slow"?100000:s=="1"?1000000:s=="5"?5000000:s=="a"?10000000:s=="b"?20000000:40000000;Serial.printf("[OK] SPI=%lu Hz; send r to initialize\n",(unsigned long)hz);}
 else if(spiMode){const uint8_t modes[]={SPI_MODE0,SPI_MODE1,SPI_MODE2,SPI_MODE3};mode=modes[s[1]-'0'];if(software)digitalWrite(PIN_SCK,mode==SPI_MODE2||mode==SPI_MODE3);startInit();}
 else if(s=="u0"||s=="u1"){alternate=s=="u1";startInit();}
 else if(mad){uint8_t next=strtoul(s.c_str()+4,nullptr,16);if(offsetX+((next&0x20)?nativeH:nativeW)>1024||offsetY+((next&0x20)?nativeW:nativeH)>1024){Serial.println("[ERR] offset + rotation exceeds diagnostic bounds");return;}madctl=next;geometry();startInit();}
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
 Serial.println("\nLUMI LCD TEST v0.6.8 | Q2/Q4 Hi-Z at boot");
#if defined(LUMI_TARGET_N32R16)
 Serial.println("TARGET N32R16 | OPI flash / OPI PSRAM");
#elif defined(LUMI_TARGET_N16R8)
 Serial.println("TARGET N16R8 | QIO flash / OPI PSRAM");
#else
 Serial.println("TARGET N8R8 | QIO flash / OPI PSRAM");
#endif
 Serial.printf("Flash=%lu bytes PSRAM=%lu bytes\n",(unsigned long)ESP.getFlashChipSize(),(unsigned long)ESP.getPsramSize());
 Serial.println("[INFO] Compiled defaults; NVS not used");
 if(autoStart){autoPending=true;autoDue=millis()+300;Serial.println("[INFO] Automatic p75 -> q1 -> reset/init in 300 ms");}
 help();status();Serial.println("Verify wiring; power = PWM then Q4 active then reset/init.");prompt();
}
void loop(){serialTick();if(autoPending&&int32_t(millis()-autoDue)>=0){autoPending=false;powerOn();}tick();if(heartbeat&&millis()-lastHeartbeat>=5000){lastHeartbeat=millis();char msg[80];snprintf(msg,sizeof(msg),"[HB] uptime=%lus job=%d",(unsigned long)(millis()/1000),job);report(msg);}if(dmaFault){cancel(false);dmaWanted=false;setBus(false);initialized=false;Serial.println("[ERR] DMA transfer failed; fallback selected, send r");}if(job==IDLE||job==POWER_WAIT||job==RESET_LOW||job==RESET_HIGH||job==SW_RESET||job==SLEEP_WAIT||job==DISPLAY_WAIT||job==HOLD||job==PROBE||!dmaActive)delay(1);else taskYIELD();}
