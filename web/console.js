const COPY={tabCtl:"Networking",tabLoc:"Location",tabScr:"Screens",tabLook:"Display",fontHdr:"Text",
  tabPreview:"Preview",previewStart:"Start preview",previewStop:"Stop preview",previewInterval:"Refresh interval",
  previewRes:"Resolution",previewSave:"Save PNG",previewSaved:"Screenshot saved",
  previewLoading:"Loading preview…",previewLive:"Live",
  previewTouch:"Live preview: touch to control the device",previewIdle:"Device screen preview",
  previewOff:"Display off",previewRetry:"Preview unavailable. Retrying…",
  tabSys:"System",tabStatus:"Device status",
  timezone:"Time zone",
  wifi:"Wi-Fi",network:"Network",password:"Password",scan:"Scan",connect:"Connect",
  wifiHint:"Join the Wi-Fi network you selected, then open the address shown on the device.",
  wifiHintSta:"Reopen this page at the address shown on the device. If it can’t connect, rejoin MeteoPlaneRadar Wi-Fi.",
  wifiNow:"Connected to",
  rsTxt:"Restarting in {t} to apply changes",rsNow:"Restart now",rsGoing:"Restarting…",
  remote:"Remote control",rangeLbl:"Range",statusHdr:"Device status",
  location:"Location",findCity:"City or town",search:"Search",found:"Matches",lat:"Latitude",lon:"Longitude",
  screens:"Screens",issHdr:"ISS",iss3d:"3D ISS graphic",iss3dHint:"Turn off to use the simple line drawing.",
  starshipHdr:"Starship",starshipShow:"When to show",
  starshipShowAlways:"Always",starshipShowDate:"Only with a Defined Launch Date",starshipShowLive:"Only with an Ongoing Launch",
  starshipShowAlwaysDesc:"Shown whenever enabled in Screens.",
  starshipShowDateDesc:"Shown only when the next launch has a day or closer date.",
  starshipShowLiveDesc:"Shown only from 1 hour before liftoff to 30 minutes after landing.",
  printerActiveOnly:"Show only while printing",printerActiveOnlyHint:"Hide the screen when the printer is idle, finished, failed or disconnected.",
  scrForecast:"Forecast",board:"Board",
  autoRotate:"Default rotation interval (s, 0 = off)",
  dotsHide:"Screen indicator dots",dotsAlways:"Always show",dots3:"Hide after 3 s",dots5:"Hide after 5 s",dots10:"Hide after 10 s",
  radar:"Weather radar",mtLegend:"Rain intensity legend (dBZ / mm/h)",
  brightness:"Brightness",clockHdr:"Clock",briDay:"Day brightness",briNight:"Night brightness",
  nightMode:"When to dim",nmManual:"When I tap the clock",nmSun:"Sunset to sunrise",nmClock:"At set times",
  nightWindow:"Night from – to",
  darkHdr:"Display sleep",darkOn:"Schedule display sleep",darkWindow:"Off from – to",
  darkAlerts:"Wake display for aircraft alerts",
  clockLayout:"Clock layout",clA:"Basic",clC:"Sun and moon times",clD:"Forecast for the next 6 hours",
  nightOffset:"Offset from sunrise/sunset (min)",
  secStyle:"Seconds ring",secOff:"Off",secDots:"Dots",secLine:"Line",secComet:"Comet",clockColor:"Clock colour",
  secColor:"Seconds colour",metric:"Metric units (m, km/h)",topBearing:"Window direction (top of radar)",
  planes:"Filters and alerts",altMin:"Minimum altitude ({u})",altMax:"Maximum altitude ({u})",
  onlyCs:"Only aircraft with a callsign",sqAlert:"Alert on emergencies (7500, 7600, 7700)",
  buzzerSquawk:"Sound buzzer for emergency alerts",
  buzzerQuotaReset:"Sound buzzer when the 5-hour limit resets",
  buzzerQuotaEmpty:"Sound buzzer when the 5-hour allowance runs out",
  openCodeKeySet:"API key configured",openCodeKeyNone:"No API key configured",
  openCodeKeySaved:"API key saved",openCodeKeyCleared:"API key removed",
  openCodeKeyRequired:"Enter an API key first.",
  openCodeKeyClearConfirm:"Remove the stored OpenCode Go API key?",
  printerCodeSet:"Access code configured",printerCodeNone:"No access code configured",
  printerCodeSaved:"Access code saved",printerCodeCleared:"Access code removed",
  printerCodeRequired:"Enter the access code first.",
  printerCodeClearConfirm:"Remove the stored printer access code?",
  watch:"Watch a callsign or ICAO address",
  planesView:"Radar view",
  planeMapLayers:"Map layers",onlineMap:"Online map",mapStyle:"Map style",planeLakes:"Lake outlines",planeRangeOutline:"tar1090 range outline",planeAirports:"Airports",planeCityNames:"City names",
  planeAirlineName:"Airline name in aircraft details",
  airportCodeFormat:"Airport codes",showRoute:"Flight route in aircraft details",planeLegend:"Altitude legend",
  pwNone:"No admin password: anyone on the network can update, import or reset the device.",pwSet:"Admin password set",
  passNote:"The password is stored and sent without encryption. If you forget it, hold BOOT for about 3 seconds at startup to erase all settings, including Wi-Fi.",
  srcTitle:"Data sources",
  system:"System",adminPass:"Admin password for factory reset",newPass:"New password",
  fwUpdate:"Firmware update",export:"Export settings",import:"Import settings",buzzerTest:"Buzzer test",reboot:"Reboot",factory:"Factory reset",
  saved:"Saved",failed:"Failed",searching:"Searching…",
  nothing:"No places found",disabled:"That screen is switched off",
  confirmReset:"Factory reset? This erases all settings, including Wi-Fi and the admin password.",wifiSaved:"Saved networks",
  wifiSavedHint:"Leave a password blank to keep it.",
  wifiSaveList:"Save networks",passStored:"Password saved",passNone:"Password",ssidPh:"Network name",
  stormOnly:"Include radar in rotation only when rain is nearby",stormDbz:"Minimum rain intensity (dBZ)",
  stormKm:"Rain within (km)",
  paHdr:"Aircraft nearby",planeAlert:"Switch to aircraft only on nearby alerts",
  paKm:"Alert radius (km)",paSec:"Alert duration (s)",
  paMode:"Show on alert",paMode0:"Aircraft details",paMode1:"Radar, then aircraft details",paMode2:"Radar with aircraft highlighted",
  clockFont:"Font (all screens)",fontThin:"Inter Thin",fontPixel:"Pixel",
  altHdr:"Colours by altitude",altBelow:"below {a}",altB1:"Boundary 1 ({u})",altB2:"Boundary 2 ({u})",
  altB3:"Boundary 3 ({u})",altDef:"Reset colours and boundaries",
  altBad:"Enter three altitude boundaries from lowest to highest, all above zero.",winHdr:"Window view",winOn:"Prioritise aircraft in window view",
  dir0:"north (N)",dir45:"north-east (NE)",dir90:"east (E)",dir135:"south-east (SE)",dir180:"south (S)",
  dir225:"south-west (SW)",dir270:"west (W)",dir315:"north-west (NW)",winW:"Viewing angle (°)",
  winKm:"Visibility (km)",
  stormSt:"Storm",planeWatchSt:"Aircraft nearby",srcIcons:"aircraft silhouettes from",
  iconHdr:"Aircraft icons",
  iconScale:"Icon size",
  iconCredit:"C-130 artwork by Peter Lowden.",
  icA319:"Airbus A318 / A319",icA320:"Airbus A320",icA321:"Airbus A321",
  icB737:"Boeing 737 short variants",icB738:"Boeing 737-800 / MAX 8",icB739:"Boeing 737-900 / MAX 9 / MAX 10",
  icA330:"Airbus A330 family",icA350:"Airbus A350 family",icA380:"Airbus A380",
  icNarrow:"other narrow-body jets",icWide:"other widebody jets",icQuad:"other four-engine jets",
  icRegional:"regional jets - CRJ, Embraer E-Jet, Fokker 100",
  icBizjet:"business jets - Citation, Learjet, Falcon, Gulfstream",
  icTwinprop:"turboprops - ATR, Dash 8, King Air, L 410",
  icLight:"light aircraft - Cessna, Piper, Zlin, ultralights",
  icMiltrans:"military transport - C-130, C-160, A400M",
  icFreighter:"heavy freighters - An-124, C-17, C-5, Il-76",icFighter:"fighters and jet trainers",
  icGlider:"gliders and motor gliders",icTilt:"tiltrotors - V-22, AW609",icHeli:"helicopters",
  icBalloon:"balloons and airships",icDrone:"drones",icGeneric:"type not identified",
  icNoTrack:"direction of flight unknown",pwChangeHdr:"Admin password",
  pwCur:"Current password (if set)",newPass2:"Confirm new password",pwChange:"Change password",
  pwMismatch:"The new passwords do not match",
  pwOffConfirm:"Remove the admin password? Anyone on the network will be able to update, import or reset the device.",
  pwWrong:"Wrong admin password",pwChanged:"Password changed",pwRemoved:"Password protection is off",
  altAbove:"above {a}",
  routeSt:"Flight route"};
let CFG={}, TAB="tPreview", REGISTRY=[], SCHEMA={};
const $=id=>document.getElementById(id);
const record=value=>value!==null&&typeof value==="object"&&!Array.isArray(value);
const own=(object,key)=>Object.prototype.hasOwnProperty.call(object,key);

function applyCopy(){
 document.querySelectorAll("[data-copy]").forEach(e=>{const t=COPY[e.dataset.copy];if(!t)return;
  e.textContent=t.replace("{u}",MET()?"m":"ft");});
   renderPreviewStatus();iconLegend();altLabels();}

// Settings that only matter with a feature switched on are hidden while it is off.
// 0.9.2: times as "HH:MM" on the page, minutes of the day in the firmware.
function tMin(v){const m=/^(\d{1,2}):(\d{2})/.exec(v||"");return m?(+m[1]*60+ +m[2])%1440:0;}
function tStr(n){n=((+n||0)%1440+1440)%1440;return String(Math.floor(n/60)).padStart(2,"0")+":"+String(n%60).padStart(2,"0");}
// Night by: 0 by hand, 1 the sun, 2 the clock = nightAuto + nightSrc.
function nmVal(){return !CFG.nightAuto?0:(CFG.nightSrc===1?2:1);}
function nightModeUi(){const v=$("nightMode").value;$("nmSunRow").classList.toggle("hide",v!=="1");$("nmClockRow").classList.toggle("hide",v!=="2");}
$("nightMode").addEventListener("change",()=>{const v=$("nightMode").value;nightModeUi();
 const patch={nightAuto:v!=="0"};
 if(v!=="0")patch.nightSrc=v==="2"?1:0;
 autoSaveObj("nightMode",patch);});
function starshipHint(){
 const v=$("starshipShow").value;
 $("starshipShowHint").textContent=COPY[v==="1"?"starshipShowDateDesc":v==="2"?"starshipShowLiveDesc":"starshipShowAlwaysDesc"];
}
function deps(){document.querySelectorAll(".dep[data-dep]").forEach(d=>{d.classList.toggle("hide",!$(d.dataset.dep).checked);});}
document.querySelectorAll(".dep[data-dep]").forEach(d=>$(d.dataset.dep).addEventListener("change",deps));

// Tabs. 0.9.8: no Save button on any of them - see autoSave() and rsBar().
const NAV_ICONS={
 tPreview:"M3 5h18v14H3z M10 9l5 3-5 3z",
 tCtl:"M7 3v3m0 4v11m10-18v11m0 4v3 M5 6h4v4H5z M15 14h4v4h-4z",
 tLoc:"M19 10c0 5-7 11-7 11s-7-6-7-11a7 7 0 1 1 14 0z M14.5 10a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0z",
 tScr:"M3 5h14v11H3z M21 9v11H7",
 tLook:"M12 2v2m0 16v2M2 12h2m16 0h2M5 5l1.5 1.5m11 11L19 19M5 19l1.5-1.5m11-11L19 5 M17 12a5 5 0 1 1-10 0 5 5 0 0 1 10 0z",
 tSys:"M10 3h4l.6 2.5 1.5.9 2.5-.7 2 3.5-1.8 1.8v2l1.8 1.8-2 3.5-2.5-.7-1.5.9L14 21h-4l-.6-2.5-1.5-.9-2.5.7-2-3.5L5.2 13v-2L3.4 9.2l2-3.5 2.5.7 1.5-.9L10 3z M14.5 12a2.5 2.5 0 1 1-5 0 2.5 2.5 0 0 1 5 0z",
 tStatus:"M22 12h-4l-3 9L9 3l-3 9H2",
 tClock:"M21 12a9 9 0 1 1-18 0 9 9 0 0 1 18 0z M12 7v5l3 2",
 tPlanes:"M12 3c1 0 1.5 1 1.5 2.5V9l7.5 5v2l-7.5-2v4l2.5 1.5V21l-4-1-4 1v-1.5l2.5-1.5v-4L3 16v-2l7.5-5V5.5C10.5 4 11 3 12 3z",
 tMeteo:"M7 15a4 4 0 0 1-.7-7.9 5.5 5.5 0 0 1 10.2.9H17a3.5 3.5 0 0 1 0 7H7z M9 18l-1 2m5-2-1 2m5-2-1 2",
 tChatGPT:"M4 5h16v12H9l-5 3z M8 11h.1m3.9 0h.1m3.9 0h.1",
 tISS:"M12 3a9 9 0 1 0 0 18 9 9 0 0 0 0-18z M3 12h18 M12 3c3 2.5 3 15.5 0 18 M12 3c-3 2.5-3 15.5 0 18",
 tStarship:"M12 2c3 2 5 6 5 10l-3 2v5l-2-2-2 2v-5l-3-2c0-4 2-8 5-10z M12 8a1.5 1.5 0 1 0 0 3a1.5 1.5 0 1 0 0-3",
 tPrinter:"M5 20V3h14v17 M3 20h18 M5 8h14 M9 5h6v5l-3 3-3-3z M8 17h8"
};
function prependIcon(element,pathData,className){
 const ns="http://www.w3.org/2000/svg";
 const svg=document.createElementNS(ns,"svg"), path=document.createElementNS(ns,"path");
 svg.setAttribute("class",className);
 svg.setAttribute("viewBox","0 0 24 24");
 svg.setAttribute("width","24");
 svg.setAttribute("height","24");
 svg.setAttribute("aria-hidden","true");
 svg.setAttribute("focusable","false");
 svg.setAttribute("fill","none");
 svg.setAttribute("stroke","currentColor");
 svg.setAttribute("stroke-width","1.75");
 svg.setAttribute("stroke-linecap","round");
 svg.setAttribute("stroke-linejoin","round");
 path.setAttribute("d",pathData);
 svg.append(path);
 element.prepend(svg);
}
function showTab(id){
 const current=[...$("tabs").children].find(b=>b.dataset.tab===id);
 if(!current)return;
 if(id!=="tPreview")stopPreview();
 TAB=id;tabVis();
 document.querySelectorAll("section.tab").forEach(s=>s.classList.toggle("hide",s.id!=id));
 for(const b of $("tabs").children){
  b.classList.toggle("on",b===current);
  if(b===current)b.setAttribute("aria-current","true");else b.removeAttribute("aria-current");
 }
 $("tabTitle").textContent=current.textContent;
 const tabs=$("tabs");
 if(tabs.scrollWidth>tabs.clientWidth){
  tabs.scrollLeft+=current.getBoundingClientRect().left-tabs.getBoundingClientRect().left
                  -(tabs.clientWidth-current.offsetWidth)/2;
 }
 window.scrollTo(0,0);
}
$("tabs").addEventListener("click",event=>{
 const b=event.target.closest("[data-tab]");
 if(b)showTab(b.dataset.tab);
});

let previewSession=null,previewStatus="",previewCapturing=false;
const PREVIEW_SIZE=480;
const PREVIEW_DOUBLE_TAP_MS=300,PREVIEW_DOUBLE_TAP_RADIUS=40; // matches Config.h in display pixels
function renderPreviewStatus(){
 const screen=$("previewScreen"), live=previewSession!==null;
 screen.classList.toggle("running",live);
 screen.setAttribute("aria-label",COPY[live?"previewTouch":"previewIdle"]);
 screen.title=live?COPY.previewTouch:"";
 const toggle=$("previewToggle");
 toggle.textContent=COPY[live?"previewStop":"previewStart"];
 toggle.setAttribute("aria-label",toggle.textContent);
 $("previewStatus").textContent=previewStatus?COPY[previewStatus]:"";
}
function setPreviewStatus(status){
 if(previewStatus===status)return;
 previewStatus=status;
 renderPreviewStatus();
}
function stopPreview(){
 if(!previewSession)return;
 const session=previewSession;
 previewSession=null;
 clearTimeout(session.timer);
 clearTimeout(session.tap?.timer);
 session.request?.abort();
 session.inputAbort.abort();
 setPreviewStatus("");
}
function schedulePreview(session,delay=Math.max(0,Number($("previewInterval").value)*1000-(performance.now()-session.started))){
 clearTimeout(session.timer);
 session.timer=setTimeout(()=>{
  session.timer=0;
  fetchPreview(session);
 },delay);
}
function paintPreview(ctx,bytes){
 const {width,height}=ctx.canvas;
 if(bytes.length!==width*height*2)throw new Error("Invalid preview frame");
 const image=ctx.createImageData(width,height);
 for(let i=0,j=0;i<bytes.length;i+=2,j+=4){
  const pixel=bytes[i]|(bytes[i+1]<<8);
  const red=pixel>>11,green=(pixel>>5)&63,blue=pixel&31;
  image.data[j]=(red<<3)|(red>>2);
  image.data[j+1]=(green<<2)|(green>>4);
  image.data[j+2]=(blue<<3)|(blue>>2);
  image.data[j+3]=255;
 }
 ctx.putImageData(image,0,0);
}
// A transient connection reset can happen before the headers or partway
// through the body. Retry the whole snapshot, never paint a partial frame.
async function readPreview(factor,touch,signal){
 const url="/api/preview?f="+factor+(touch?"&touch="+touch.ticket:"");
 for(let attempt=0;;attempt++){
  if(signal.aborted)throw new Error("Preview cancelled");
  let delay=200;
  try{
   const response=await fetch(url,{signal,cache:"no-store"});
   if(response.status===202||response.status===204)return {status:response.status};
   if(response.status===429)delay=1000;
   if(!response.ok)throw new Error("Preview unavailable");
   const bytes=new Uint8Array(await response.arrayBuffer());
   if(bytes.length!==2*(PREVIEW_SIZE/factor)**2)throw new Error("Incomplete preview");
   return {status:response.status,bytes};
  }catch(error){
   if(signal.aborted||attempt>=1)throw error;
   await new Promise(resolve=>setTimeout(resolve,delay));
  }
 }
}
async function fetchPreview(session){
 if(session!==previewSession)return;
 session.started=performance.now();
 const request=new AbortController();
 session.request=request;
 const timeout=setTimeout(()=>request.abort(),12000);
 const touch=session.touchRefresh;
 let waitingForTouch=false;
 try{
  const {status,bytes}=await readPreview(Number($("previewRes").value),touch,request.signal);
  if(status===202){waitingForTouch=true;return;}
  const off=status===204;
  if(session!==previewSession)return;
  const ctx=$("previewFrame").getContext("2d");
  if(off)ctx.clearRect(0,0,ctx.canvas.width,ctx.canvas.height);
  else paintPreview(ctx,bytes);
  setPreviewStatus(off?"previewOff":"previewLive");
 }catch(e){if(session===previewSession)setPreviewStatus("previewRetry");}
 finally{
  clearTimeout(timeout);
  session.request=null;
  if(session===previewSession){
   if(touch&&touch===session.touchRefresh&&(!waitingForTouch||performance.now()>=touch.deadline)){
    session.touchRefresh=null;
   }
   if(session.touchRefresh)schedulePreview(session,session.touchRefresh===touch?50:0);
   else schedulePreview(session);
  }
 }
}
function startPreview(){
 if(previewSession)return;
 previewSession={timer:0,request:null,touchRefresh:null,contact:null,tap:null,
  inputAbort:new AbortController(),touchChain:Promise.resolve()};
 setPreviewStatus("previewLoading");
 fetchPreview(previewSession);
}
$("previewToggle").addEventListener("click",()=>{
 if(previewCapturing)return;
 if(previewSession){stopPreview();return;}
 if(TAB!=="tPreview"||document.hidden)return;
 startPreview();
});

// Classify contacts on the preview before sending so double-tap timing uses
// pointer events, even when requests are delayed or arrive close together.
function previewPoint(event){
 const rect=$("previewScreen").getBoundingClientRect();
 const x=Math.round((event.clientX-rect.left)/rect.width*PREVIEW_SIZE);
 const y=Math.round((event.clientY-rect.top)/rect.height*PREVIEW_SIZE);
 return {x:Math.max(0,Math.min(PREVIEW_SIZE-1,x)),y:Math.max(0,Math.min(PREVIEW_SIZE-1,y))};
}
function previewOnGlass(x,y){
 const dx=x-PREVIEW_SIZE/2,dy=y-PREVIEW_SIZE/2;
 return dx*dx+dy*dy<=PREVIEW_SIZE*PREVIEW_SIZE/4;
}
function previewTrack(touch,event){
 const p=previewPoint(event);
 touch.lastX=p.x;touch.lastY=p.y;
 const tx=Math.abs(p.x-touch.startX),ty=Math.abs(p.y-touch.startY);
 if(tx>touch.travelX)touch.travelX=tx;
 if(ty>touch.travelY)touch.travelY=ty;
}
function previewGesture(touch,now){
 const dx=touch.lastX-touch.startX,dy=touch.lastY-touch.startY;
 const adx=Math.abs(dx),ady=Math.abs(dy),duration=now-touch.started;
 if(duration<=700&&ady>=70&&adx<=90&&ady>adx)
  return {kind:"vertical",x:touch.lastX,y:touch.lastY,dir:dy<0?1:-1};
 if(duration<=700&&adx>=70&&ady<=90)
  return {kind:"horizontal",x:touch.lastX,y:touch.lastY,dir:dx<0?1:-1};
 if(touch.travelX<60&&touch.travelY<60){
  if(duration>=500)return {kind:"hold",x:touch.startX,y:touch.startY,dir:0};
  return {kind:"tap",x:touch.lastX,y:touch.lastY,dir:0};
 }
 return null;
}
function sendPreviewTouch(session,gesture){
 session.touchChain=session.touchChain.then(async()=>{
  if(session!==previewSession)return;
  const response=await api("/api/touch",gesture,session.inputAbort.signal);
  if(!response.ok)return;
  const {ticket}=await response.json();
  if(session!==previewSession)return;
  // The ticket also covers the case where a finger on the glass delays dispatch.
  session.touchRefresh={ticket,deadline:performance.now()+3000};
  if(!session.request)schedulePreview(session,0);
 }).catch(()=>{});
}
function nearbyPreviewTaps(a,b){
 const dx=a.x-b.x,dy=a.y-b.y;
 return dx*dx+dy*dy<=PREVIEW_DOUBLE_TAP_RADIUS*PREVIEW_DOUBLE_TAP_RADIUS;
}
function finishPreviewTap(session){
 const tap=session.tap;
 if(!tap)return;
 clearTimeout(tap.timer);
 session.tap=null;
 sendPreviewTouch(session,tap.gesture);
}
const previewSurface=$("previewScreen");
previewSurface.addEventListener("pointerdown",event=>{
 const session=previewSession;
 if(!session||previewCapturing||session.contact)return;
 if(!event.isPrimary||(event.pointerType==="mouse"&&event.button!==0))return;
 const p=previewPoint(event);
 if(!previewOnGlass(p.x,p.y))return;
 const tap=session.tap;
 if(tap){
  if(event.timeStamp-tap.released<=PREVIEW_DOUBLE_TAP_MS&&nearbyPreviewTaps(tap.gesture,p)){
   clearTimeout(tap.timer); // the second tap has started within the window
  }else finishPreviewTap(session);
 }
 event.preventDefault();
 try{previewSurface.setPointerCapture(event.pointerId);}catch(e){}
 session.contact={id:event.pointerId,startX:p.x,startY:p.y,lastX:p.x,lastY:p.y,
  travelX:0,travelY:0,started:event.timeStamp};
});
previewSurface.addEventListener("pointermove",event=>{
 const touch=previewSession?.contact;
 if(!touch||event.pointerId!==touch.id)return;
 event.preventDefault();
 previewTrack(touch,event);
});
previewSurface.addEventListener("pointerup",event=>{
 const session=previewSession,touch=session?.contact;
 if(!touch||event.pointerId!==touch.id)return;
 event.preventDefault();
 session.contact=null;
 previewTrack(touch,event);
 const gesture=previewGesture(touch,event.timeStamp);
 if(!gesture){finishPreviewTap(session);return;}
 if(gesture.kind!=="tap"){
  session.tap=null; // a swipe or hold takes precedence over an unresolved tap
  sendPreviewTouch(session,gesture);
  return;
 }
 const first=session.tap?.gesture;
 if(first&&nearbyPreviewTaps(first,gesture)){
  session.tap=null;
  sendPreviewTouch(session,{...gesture,kind:"doubletap",firstX:first.x,firstY:first.y});
  return;
 }
 finishPreviewTap(session);
 session.tap={gesture,released:event.timeStamp,timer:setTimeout(()=>finishPreviewTap(session),PREVIEW_DOUBLE_TAP_MS)};
});
function cancelPreviewTouch(event){
 const session=previewSession;
 if(session?.contact?.id!==event.pointerId)return;
 session.contact=null;
 finishPreviewTap(session);
}
// A second finger can land outside the preview's hit area while the first
// has pointer capture. Cancel the whole contact, and ignore the secondary pointer.
document.addEventListener("pointerdown",event=>{
 const contact=previewSession?.contact;
 if(contact&&event.pointerType==="touch"&&event.pointerId!==contact.id){
  previewSession.contact=null;
  finishPreviewTap(previewSession);
 }
},true);
previewSurface.addEventListener("pointercancel",cancelPreviewTouch);
previewSurface.addEventListener("lostpointercapture",cancelPreviewTouch);
previewSurface.addEventListener("contextmenu",event=>{if(previewSession)event.preventDefault();});
previewSurface.addEventListener("dblclick",event=>{if(previewSession)event.preventDefault();});
previewSurface.addEventListener("dragstart",event=>event.preventDefault());
for(const name of ["gesturestart","gesturechange","gestureend"]){
 previewSurface.addEventListener(name,event=>{if(previewSession)event.preventDefault();},{passive:false});
}
const previewInterval=$("previewInterval");
try{
 const saved=localStorage.getItem("mprPreviewInterval");
 if([...previewInterval.options].some(option=>option.value===saved))previewInterval.value=saved;
}catch(e){}
previewInterval.addEventListener("change",()=>{
 try{localStorage.setItem("mprPreviewInterval",previewInterval.value);}catch(e){}
 if(previewSession?.timer&&!previewSession.touchRefresh)schedulePreview(previewSession);
});
const previewRes=$("previewRes");
try{
 const saved=localStorage.getItem("mprPreviewRes");
 if([...previewRes.options].some(option=>option.value===saved))previewRes.value=saved;
}catch(e){}
function applyPreviewRes(){
 const cv=$("previewFrame");
 cv.width=480/Number(previewRes.value);cv.height=cv.width;
}
applyPreviewRes();
previewRes.addEventListener("change",()=>{
 try{localStorage.setItem("mprPreviewRes",previewRes.value);}catch(e){}
 const resume=previewSession!==null;
 stopPreview();
 applyPreviewRes();
 if(resume)startPreview();
});
$("previewSave").addEventListener("click",async()=>{
 // Take the preview slot for ourselves: stop the live session first so its
 // periodic fetch cannot race this request, and resume it afterwards.
 const resume=previewSession!==null;
 stopPreview();
 previewCapturing=true;
 $("previewToggle").disabled=$("previewSave").disabled=previewRes.disabled=true;
 const factor=Number(previewRes.value);
 const request=new AbortController();
 const timeout=setTimeout(()=>request.abort(),12000);
 try{
  const {status,bytes}=await readPreview(factor,null,request.signal);
  if(status===204){msg(COPY.previewOff,"warn");return;}
  const cv=$("previewFrame");
  cv.width=480/factor;cv.height=cv.width;
  paintPreview(cv.getContext("2d"),bytes);
  const blob=await new Promise(res=>cv.toBlob(res,"image/png"));
  if(!blob)throw new Error("Screenshot failed");
  const a=document.createElement("a");
  a.href=URL.createObjectURL(blob);
  a.download="meteoplaneradar-"+cv.width+"x"+cv.height+".png";
  a.click();
  setTimeout(()=>URL.revokeObjectURL(a.href),1000);
  msg(COPY.previewSaved,"ok");
 }catch(e){msg(COPY.failed,"err");}
 finally{
  clearTimeout(timeout);
  previewCapturing=false;
  $("previewToggle").disabled=$("previewSave").disabled=previewRes.disabled=false;
  if(resume&&TAB==="tPreview"&&!document.hidden)startPreview();
 }
});
document.addEventListener("visibilitychange",()=>{if(document.hidden)stopPreview();});
window.addEventListener("pagehide",stopPreview);

// Keep the aircraft and weather radar tabs reachable while their alert or
// storm-only mode is on. The active tab stays visible until you leave it.
const SCREEN_TABS=new Map([
 ["clock","tClock"],["planes","tPlanes"],["meteo","tMeteo"],["chatgpt","tChatGPT"],
 ["iss","tISS"],["starship","tStarship"],["printer","tPrinter"],
]);
const screenInput=key=>$("screen-"+key);
const screenDuration=key=>$("screen-duration-"+key);
const dataScreens=()=>REGISTRY.filter(({key})=>key!=="settings");
function drawRegistry(){
 const options=$("screenOptions");
 options.replaceChildren();
 $("tabs").querySelectorAll("[data-screen]").forEach(b=>b.remove());
 for(const {key,name} of REGISTRY){
  const row=document.createElement("div"), label=document.createElement("label");
  row.className="screen-option";
  row.id="screen-row-"+key;
  label.className="chk";
  const input=document.createElement("input"), caption=document.createElement("span");
  input.type="checkbox";
  input.id="screen-"+key;
  input.checked=key==="settings"||!!CFG.screens?.[key];
  input.disabled=key==="settings";
  input.addEventListener("change",()=>{
   const screens=Object.fromEntries(dataScreens().map(({key})=>[key,screenInput(key).checked]));
   autoSave("screens",screens);
   tabVis();
  });
  caption.textContent=name;
  label.append(input,caption);
  row.append(label);
  if(key!=="settings"){
   const duration=document.createElement("input"), order=document.createElement("div");
   duration.type="number";
   duration.id="screen-duration-"+key;
   duration.min="0";duration.max="3600";duration.step="1";duration.placeholder="0";
   duration.setAttribute("aria-label",`${name} duration in seconds (blank or 0 uses the default interval)`);
   duration.addEventListener("change",()=>{
    const seconds=duration.value===""&&!duration.validity.badInput?0:duration.valueAsNumber;
    if(validField(duration,"screenSeconds",seconds)){
     autoSaveObj(duration.id,{screenSeconds:{[key]:seconds}});
    }
   });
   order.className="screen-order";
   for(const step of [-1,1]){
    const b=document.createElement("button");
    b.className="sec";
    b.textContent=step<0?"↑":"↓";
    b.setAttribute("aria-label",`Move ${name} ${step<0?"up":"down"}`);
    b.addEventListener("click",()=>{
     if(b.getAttribute("aria-disabled")==="true")return;
     const keys=dataScreens().map(screen=>screen.key);
     const i=keys.indexOf(key), next=i+step;
     [keys[i],keys[next]]=[keys[next],keys[i]];
     applyScreenOrder(keys);
     b.focus();
     autoSave("screenOrder",keys);
    });
    order.append(b);
   }
   row.append(duration,order);
  }
  options.append(row);
  if(!SCREEN_TABS.has(key))continue;
  const b=document.createElement("button");
   b.dataset.tab=SCREEN_TABS.get(key);
   b.dataset.screen=key;
   b.textContent=name;
   prependIcon(b,NAV_ICONS[b.dataset.tab],"nav-icon");
   $("tabs").append(b);
 }
}
function applyScreenOrder(order){
 const available=new Map(dataScreens().map(screen=>[screen.key,screen]));
 const ordered=[];
 for(const key of order??[]){
  if(!available.has(key))continue;
  ordered.push(available.get(key));
  available.delete(key);
 }
 REGISTRY=[...ordered,...available.values(),...REGISTRY.filter(({key})=>key==="settings")];
 const last=dataScreens().length-1;
 REGISTRY.forEach(({key},index)=>{
  const row=$("screen-row-"+key);
  $("screenOptions").append(row);
  const controls=row.querySelectorAll(".screen-order button");
  if(controls.length){
   controls[0].setAttribute("aria-disabled",String(index===0));
   controls[1].setAttribute("aria-disabled",String(index===last));
  }
  const nav=[...$("tabs").children].find(b=>b.dataset.screen===key);
  if(nav)$("tabs").append(nav);
 });
 if($("scrBtns").children.length){
  const byId=new Map([...$("scrBtns").children].map(b=>[Number(b.dataset.screenId),b]));
  for(const {id} of REGISTRY)$("scrBtns").append(byId.get(id));
 }
 tabVis();
}
function tabVis(){
 let first=true;
 for(const b of $("tabs").querySelectorAll("[data-screen]")){
  const key=b.dataset.screen;
  const on=screenInput(key).checked||
   (key==="planes"&&$("planeAlert").checked)||(key==="meteo"&&$("stormOnly").checked);
  const visible=on||TAB===b.dataset.tab;
  b.classList.toggle("hide",!visible);
  b.classList.toggle("screen-start",visible&&first);
  if(visible)first=false;
 }
}
["planeAlert","stormOnly"]
 .forEach(id=>$(id).addEventListener("change",tabVis));

// One timer: an older message's timeout must not wipe a newer message early.
let msgT=0;
function msg(t,c){$("msg").textContent=t;$("msg").className=c||"";clearTimeout(msgT);msgT=setTimeout(()=>{$("msg").textContent=""},4000);}
function rgb565ToHex(v){const r=(v>>11&31)*255/31|0,g=(v>>5&63)*255/63|0,b=(v&31)*255/31|0;
 return "#"+[r,g,b].map(x=>x.toString(16).padStart(2,"0")).join("");}
function hexToRgb565(h){const r=parseInt(h.substr(1,2),16),g=parseInt(h.substr(3,2),16),b=parseInt(h.substr(5,2),16);
 return ((r>>3)<<11)|((g>>2)<<5)|(b>>3);}

function drawScrBtns(cur,enabled){
 const container=$("scrBtns");
 if(!container.children.length){
  for(const {id,name} of REGISTRY){
   const button=document.createElement("button");
   button.textContent=name;
   button.dataset.screenId=id;
   button.addEventListener("click",()=>goScreen(id));
   container.append(button);
  }
 }
 REGISTRY.forEach(({id,key},index)=>{
  const button=container.children[index], selected=id===Number(cur);
  button.classList.toggle("sec",!selected);
  button.setAttribute("aria-pressed",String(selected));
  button.disabled=key!=="settings"&&!(enabled?.[id]??CFG.screens?.[key]);
 });
}
// POST JSON. A 403 from a protected action means the admin password did not
// match - said in words rather than as a bare "Failed".
async function api(u,b,signal){
 return fetch(u,{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify(b||{}),signal});
}
async function errorText(response,body){
 if(response.status===403)return COPY.pwWrong;
 const error=(body??await response.json().catch(()=>({})))?.error;
 const known={
  json:"The device could not read the JSON.",
  config:"Expected a settings object.",
  screens:"Keep at least one data screen enabled.",
  lat:"Check the latitude and longitude. Both cannot be zero.",
  altMax:"Maximum altitude must be higher than minimum altitude and within the supported range.",
  altBands:"Use three strictly increasing altitude boundaries within the supported range.",
  screenOrder:"List each data screen exactly once in the rotation order.",
  screenSeconds:"Set screen durations to whole seconds from 0 to 3600. Settings has no duration.",
  planeSource:"Aircraft source must be adsb.fi (0) or tar1090 (1).",
  tar1090Url:"Enter a full HTTP or HTTPS tar1090 aircraft.json URL.",
  chatGPTQuotaUrl:"Enter a full HTTP or HTTPS AI Usage feed URL.",
  claudeQuotaUrl:"Enter a full HTTP or HTTPS AI Usage feed URL.",
  openCodeUsageKey:"Enter a valid API key (printable characters without spaces).",
  printerHost:"Enter the printer’s IP address or host name, without http://.",
  printerCode:"Enter the access code as shown on the printer, without spaces.",
  cartoApiKey:"Enter the CARTO Basemaps API key using only letters, numbers, hyphens, underscores, periods or tildes.",
  usageProvider:"Keep at least one AI Usage provider enabled.",
  usageOrder:"AI Usage display order must list each provider once.",
 };
 if(typeof error==="string"&&own(known,error))return known[error];
 if(typeof error==="string"&&own(SCHEMA,error)){
  const rule=SCHEMA[error];
  return `${rule.label||error}: ${rule.min!==undefined&&rule.max!==undefined?
   `enter a value from ${rule.min} to ${rule.max}.`:"invalid value."}`;
 }
 if(typeof error==="string"&&error.startsWith("screens.")){
  return `Invalid setting for ${error.slice(8)}. Screen settings must be true or false; Settings must stay enabled.`;
 }
 if(typeof error==="string"&&error){
  return /^[\w.-]+$/.test(error)?`Invalid or unsupported setting: ${error}.`:error;
 }
 return `The device rejected the request (HTTP ${response.status}).`;
}
async function post(u,b){try{const r=await api(u,b);
 if(r.status==409)msg(COPY.disabled,"warn");else if(!r.ok)msg(await errorText(r),"err");
 await status();}catch(e){msg(COPY.failed,"err")}}
function goScreen(i){post("/api/screen",{index:i});}
function stepScreen(d){post("/api/screen",{step:d});}
let displayOn=true;
function showDisplay(on){displayOn=on;$("displayBtn").textContent=on?"Switch display off":"Switch display on";}
// Uses the command's own answer, so a dropped status request cannot leave the
// button offering what has just been done.
async function toggleDisplay(){
 const on=!displayOn,button=$("displayBtn");
 button.disabled=true;
 try{const r=await api("/api/display",{on});
  if(r.ok)showDisplay(on);else msg(await errorText(r),"err");
 }catch(e){msg(COPY.failed,"err");}
 button.disabled=false;
}
function stepRange(d){post("/api/range",{step:d});}
// The buzzer test is a one-shot action, not a setting: it just asks loop() to
// sound the buzzer for a second. The POST only queues the request, so there is
// no value to send and nothing to wait for - the beep is the confirmation.
function doBuzzer(){post("/api/buzzer");}

// --- Automatic saving -------------------------------------------------------
// The API applies only the keys it actually receives, so a single field can be
// sent on its own without disturbing anything else.
//
// 0.9.8: every field, including the three that need a restart (the location,
// the set of screens, the radar source). The device holds those back and says
// so in its answer; the page then shows the restart bar. Nothing restarts
// mid-keystroke: fields are sent on "change", and the device waits 2 minutes
// after the last such change before restarting by itself.
let saveTimer=0, saveQueue=Promise.resolve();
const pendingSaves=new Map();
function autoSave(key,value){autoSaveObj(key,{[key]:value});}
function autoSaveObj(key,patch){
 pendingSaves.delete(key);
 pendingSaves.set(key,patch);
 $("saveState").textContent="Saving…";
 clearTimeout(saveTimer);
 saveTimer=setTimeout(flushSaves,350);
}
function mergeSettings(target,patch){
 for(const [key,value] of Object.entries(patch)){
  if(key==="screens"||key==="screenSeconds")target[key]={...target[key],...value};
  else target[key]=value;
 }
}
async function writeSettings(patch){
 const response=await api("/api/config",patch);
 if(!response.ok)throw new Error(await errorText(response));
 mergeSettings(CFG,patch);
 rsBar(await response.json().catch(()=>null));
}
function flushSaves(){
 clearTimeout(saveTimer);
 if(!pendingSaves.size)return saveQueue;
 const patches=[...pendingSaves.values()];
 pendingSaves.clear();
 saveQueue=saveQueue.then(async()=>{
  let failure="";
  for(const patch of patches){
   try{await writeSettings(patch);}
   catch(error){failure=error.message;}
  }
  if(failure)msg(failure,"err");
  if(!pendingSaves.size)$("saveState").textContent=failure?"Some changes could not be saved":"Changes saved";
 });
 return saveQueue;
}

// The restart bar (0.9.8). Shown on every tab while the device holds changes
// that need a restart, with the device's own countdown; "Restart now" writes
// them and restarts at once.
let RS_LEFT=0,RS_GOING=false;
function rsDraw(){
 const on=RS_GOING||RS_LEFT>0;
 $("rsBar").classList.toggle("hide",!on);document.body.classList.toggle("hasbar",on);
 $("rsBar").querySelector("button").classList.toggle("hide",RS_GOING);
 if(RS_GOING){$("rsTxt").textContent=COPY.rsGoing;return;}
 if(on)$("rsTxt").textContent=COPY.rsTxt.replace("{t}",Math.floor(RS_LEFT/60)+":"+String(RS_LEFT%60).padStart(2,"0"));
}
function rsBar(j){if(!j||j.restartIn===undefined||RS_GOING)return;RS_LEFT=+j.restartIn||0;rsDraw();}
setInterval(()=>{if(RS_GOING)return;if(RS_LEFT>0){RS_LEFT--;if(RS_LEFT==0)rsWait();else rsDraw();}},1000);
// The device is going down: wait for it to answer again, then reload.
function rsWait(){
 RS_GOING=true;rsDraw();
 const t0=Date.now();
 const poll=async()=>{try{const r=await fetch("/api/status",{cache:"no-store"});if(r.ok&&Date.now()-t0>4000){location.reload();return;}}catch(e){}
  setTimeout(poll,1500);};
 setTimeout(poll,3000);
}
async function restartNow(){await flushSaves();try{await fetch("/api/reboot",{method:"POST"});}catch(e){}rsWait();}

// Send latitude and longitude together.
function saveLoc(){
 const patch={lat:$("lat").valueAsNumber,lon:$("lon").valueAsNumber};
 if(!validField($("lat"),"lat",patch.lat)||!validField($("lon"),"lon",patch.lon))return;
 autoSaveObj("loc",patch);
}
["lat","lon"].forEach(id=>$(id).addEventListener("change",saveLoc));

const PLANE_LABEL_FIELDS=[
 "planeLabelCallsign","planeLabelFlight","planeLabelRoute","planeLabelRegistration",
 "planeLabelType","planeLabelAltitude","planeLabelSpeed",
];
function hasPlaneLabelText(){return PLANE_LABEL_FIELDS.some(key=>$(key).checked);}
function updatePlaneLabelMode(logo){
 const text=hasPlaneLabelText();
 $("planeLabelMode").value=logo?(text?"both":"logo"):(text?"text":"off");
 $("planeLabelFields").classList.toggle("hide",!text);
 $("planeLogoOptions").classList.toggle("hide",!logo);
}
function savePlaneLabelMode(){
 const mode=$("planeLabelMode").value;
 const logo=mode==="logo"||mode==="both";
 const text=mode==="text"||mode==="both";
 if(text&&!hasPlaneLabelText())$("planeLabelCallsign").checked=true;
 // Batch the mode and its checkboxes into one request and one NVS update.
 const patch={planeAirlineLogos:logo};
 for(const key of PLANE_LABEL_FIELDS){
  if(!text)$(key).checked=false;
  patch[key]=$(key).checked;
 }
 updatePlaneLabelMode(logo);
 autoSaveObj("planeLabelMode",patch);
}

// [id, event, JSON key, how to read the value]
const AUTO = [
 ["metric","change","metric",e=>e.checked],
 ["topBearing","change","topBearing",e=>+e.value],
 ["briDay","input","briDay",e=>+e.value],
 ["briNight","input","briNight",e=>+e.value],
 ["nightFrom","change","nightFrom",e=>tMin(e.value)],
 ["nightTo","change","nightTo",e=>tMin(e.value)],
 ["darkOn","change","darkOn",e=>e.checked],
 ["darkFrom","change","darkFrom",e=>tMin(e.value)],
 ["darkTo","change","darkTo",e=>tMin(e.value)],
 ["darkAlerts","change","darkAlerts",e=>e.checked],
 ["clockLayout","change","clockLayout",e=>+e.value],
 ["clockZone1","change","clockZone1",e=>e.value],
 ["clockZone2","change","clockZone2",e=>e.value],
 ["clockZone3","change","clockZone3",e=>e.value],
 ["nightOffset","change","nightOffset",e=>+e.value],
 ["secStyle","change","secStyle",e=>+e.value],
 ["clockColor","change","clockColor",e=>hexToRgb565(e.value)],
 ["secColor","change","secColor",e=>hexToRgb565(e.value)],
 ["altMin","change","altMin",e=>fOut(e.valueAsNumber,"altMin",FILT_FT[0])],
 ["altMax","change","altMax",e=>fOut(e.valueAsNumber,"altMax",FILT_FT[1])],
 ["onlyCallsign","change","onlyCallsign",e=>e.checked],
  ["squawkAlert","change","squawkAlert",e=>e.checked],
  ["buzzerSquawk","change","buzzerSquawk",e=>e.checked],
 ["meteoLegend","change","meteoLegend",e=>e.checked],
 ["meteoLakes","change","meteoLakes",e=>e.checked],
 ["meteoAirports","change","meteoAirports",e=>e.checked],
 ["meteoCityNames","change","meteoCityNames",e=>e.checked],
 ["iss3d","change","iss3d",e=>e.checked],
 ["starshipShow","change","starshipShow",e=>+e.value],
 ["printerActiveOnly","change","printerActiveOnly",e=>e.checked],
 ["showRoute","change","showRoute",e=>e.checked],
 ["planeLegend","change","planeLegend",e=>e.checked],
 ["onlineMap","change","onlineMap",e=>e.checked],
 ["mapStyle","change","mapStyle",e=>+e.value],
 ["planeLakes","change","planeLakes",e=>e.checked],
 ["planeRangeOutline","change","planeRangeOutline",e=>e.checked],
 ["planeAirports","change","planeAirports",e=>e.checked],
 ["planeCityNames","change","planeCityNames",e=>e.checked],
 ...PLANE_LABEL_FIELDS.map(key=>[key,"change",key,e=>e.checked]),
 ["planeMilitary","change","planeMilitary",e=>e.checked],
 ["planeAirlineLogoScale","input","planeAirlineLogoScale",e=>+e.value],
 ["planeAirlineLogoBackground","change","planeAirlineLogoBackground",e=>e.value],
 ["planeAirlineName","change","planeAirlineName",e=>e.checked],
 ["airportCodeFormat","change","airportCodeFormat",e=>e.value],
 ["watch","change","watch",e=>e.value],
 ["autoRotate","change","autoRotate",e=>+e.value],
 ["dotsHide","change","dotsHide",e=>+e.value],
 ["clockFont","change","clockFont",e=>+e.value],
 ["stormOnly","change","stormOnly",e=>e.checked],
 ["stormDbz","change","stormDbz",e=>+e.value],
 ["stormKm","change","stormKm",e=>+e.value],
 ["planeSource","change","planeSource",e=>+e.value],
 ["radarDensity","change","radarDensity",e=>+e.value],
 ["planePollSec","change","planePollSec",e=>e.valueAsNumber],
 ["planeTrailMin","change","planeTrailMin",e=>e.valueAsNumber],
 ["tar1090Url","change","tar1090Url",e=>e.value.trim()],
  ["chatGPTQuotaUrl","change","chatGPTQuotaUrl",e=>e.value.trim()],
  ["printerHost","change","printerHost",e=>e.value.trim()],
  ["usageChatGPT","change","usageChatGPT",e=>e.checked],
  ["usageOpenCode","change","usageOpenCode",e=>e.checked],
  ["claudeQuotaUrl","change","claudeQuotaUrl",e=>e.value.trim()],
  ["usageClaude","change","usageClaude",e=>e.checked],
  ["buzzerQuotaReset","change","buzzerQuotaReset",e=>e.checked],
  ["buzzerQuotaEmpty","change","buzzerQuotaEmpty",e=>e.checked],
 ["planeAlert","change","planeAlert",e=>e.checked],
 ["planeAlertKm","change","planeAlertKm",e=>+e.value],
 ["planeAlertSec","change","planeAlertSec",e=>+e.value],
 ["planeAlertMode","change","planeAlertMode",e=>+e.value],
 ["windowOn","change","windowOn",e=>e.checked],
 ["windowWidth","change","windowWidth",e=>+e.value],
 ["windowKm","change","windowKm",e=>+e.value],
 ["iconScale","input","planeIconScale",e=>+e.value],
];
// The altitude levels and the colours each go as one set - applied one value
// at a time, the levels would pass through an out-of-order state and be refused.
["ab0","ab1","ab2"].forEach(id=>{$(id).addEventListener("change",()=>altSave("bands"));$(id).addEventListener("input",altLabels);});
["ac0","ac1","ac2","ac3"].forEach(id=>$(id).addEventListener("change",()=>altSave("colors")));
// 0.8.7: altitudes follow the units option. The firmware keeps the colour
// boundaries in metres and the filter in feet; the page shows both in metres
// with "Metric units" on and in feet with it off, and converts on the way in
// and out. Feet are rounded to 100 ft and metres to 100 m (filter) or 1 m
// (boundaries), so a value typed in either unit reads back the same.
function MET(){return $("metric").checked;}
const bandIn=m=>MET()?m:Math.round(m/0.3048/100)*100;          // stored m -> field
const bandOut=v=>MET()?Math.round(v):Math.round(v*0.3048);     // field -> stored m
const fIn=ft=>MET()?Math.round(ft*0.3048/100)*100:ft;          // stored ft -> field
function fOut(value,key,previous){
 if(value===fIn(previous))return previous;
 const rule=SCHEMA[key];
 if(value===fIn(rule?.max??60000))return rule?.max??60000;
 if(value===fIn(rule?.min??0))return rule?.min??0;
 return Math.round(MET()?value/0.3048:value);
}
let BANDS_M=[2000,6000,10000],FILT_FT=[0,60000];
function unitFields(){
 BANDS_M.forEach((m,i)=>{const e=$("ab"+i);e.value=bandIn(m);e.step=MET()?100:500;
  e.min=bandIn(SCHEMA.altBands?.min??100);e.max=bandIn(SCHEMA.altBands?.max??20000);});
 ["altMin","altMax"].forEach((id,i)=>{const e=$(id);e.value=fIn(FILT_FT[i]);e.step=MET()?100:500;
  e.min=fIn(SCHEMA[id]?.min??0);e.max=fIn(SCHEMA[id]?.max??60000);});
  document.querySelectorAll("[data-copy=altB1],[data-copy=altB2],[data-copy=altB3],[data-copy=altMin],[data-copy=altMax]")
  .forEach(e=>{
    e.textContent=COPY[e.dataset.copy].replace("{u}",MET()?"m":"ft");
  });
 altLabels();
}
$("metric").addEventListener("change",unitFields);
// A field still showing what was loaded keeps the exact stored metres - so
// changing one boundary in feet does not nudge the other two by rounding.
function altBands(){return[0,1,2].map(i=>{const v=+$("ab"+i).value;return v===bandIn(BANDS_M[i])?BANDS_M[i]:bandOut(v);});}
function altColors(){return[0,1,2,3].map(i=>hexToRgb565($("ac"+i).value));}
function altOk(b){return b[0]>0&&b[0]<b[1]&&b[1]<b[2];}
// The colour rows say which altitudes they cover, from the boundaries above:
// "below 2 km", "2-6 km", ... "above 10 km".
function km(v){return (Math.round(v/100)/10).toString();}
// Feet to the nearest 100, grouped by thousands: 6 600 (cs, sk), 6,600 (en).
function ftx(m){return (Math.round(m/0.3048/100)*100).toLocaleString("en-US");}
function altLabels(){
 const b=altBands(),T=COPY,f=MET()?km:ftx,u=MET()?" km":" ft";
 const lab=[T.altBelow.replace("{a}",f(b[0])+u),f(b[0])+"–"+f(b[1])+u,
            f(b[1])+"–"+f(b[2])+u,T.altAbove.replace("{a}",f(b[2])+u)];
 lab.forEach((t,i)=>{if($("al"+i))$("al"+i).textContent=t;});
}
function altSave(what){
 if(what=="bands"){
  const b=altBands();
  if(!altOk(b)){msg(COPY.altBad,"warn");return;}
  if(!b.every((v,i)=>validField($("ab"+i),"altBands",v)))return;
  BANDS_M=b;autoSave("altBands",b);
 }
 else autoSave("altColors",altColors());
}
function altDefaults(){
 BANDS_M=(SCHEMA.altBands?.default??[2000,6000,10000]).slice();
 const colors=SCHEMA.altColors?.default??[0xF800,0xFC00,0xFFE0,0x001F];
 colors.forEach((v,i)=>$("ac"+i).value=rgb565ToHex(v));
 autoSaveObj("altDefaults",{altBands:BANDS_M,altColors:colors});
 unitFields();
}
let wired=false;   // load() runs again after an import - wire only once
function wireAutoSave(){
 if(wired)return;wired=true;
 AUTO.forEach(([id,ev,key,get])=>{
  if(PLANE_LABEL_FIELDS.includes(key))return; // handled by the group below
  const el=$(id); if(!el) return;
  el.addEventListener(ev,()=>{
   const value=get(el);
   if(!validField(el,key,value))return;
   if(key==="altMin"||key==="altMax"){
    FILT_FT[key==="altMin"?0:1]=value;
    const [altMin,altMax]=FILT_FT;
    if(altMin>=altMax){msg("Maximum altitude must be higher than minimum altitude.","err");return;}
    autoSaveObj("altFilter",{altMin,altMax});
   }else autoSave(key,value);
  });
 });
 $("planeLabelMode").addEventListener("change",savePlaneLabelMode);
 $("planeLabelFields").addEventListener("change",()=>{
  const mode=$("planeLabelMode");
  updatePlaneLabelMode(mode.value==="logo"||mode.value==="both");
  savePlaneLabelMode();
  if(!hasPlaneLabelText())mode.focus();
 });
 $("planeAirlineLogoScale").addEventListener("input",updateAirlineLogoScale);
 $("starshipShow").addEventListener("change",starshipHint);
}

// Compound controls map to the same API fields used when saving and importing.
const EXTRA_FIELDS=[
 ["lat","lat"],["lon","lon"],["nightAuto","nightMode"],["nightSrc","nightMode"],
 ["altBands","ab0"],["altColors","ac0"],["screens","screenOptions"],
 ["screenOrder","screenOptions"],["screenSeconds","screenOptions"],
 ["planeAirlineLogos","planeLabelMode"],
];
function controlLabel(field){
 const label=field.labels?.[0]??field.closest(".row")?.querySelector("label");
 if(label?.contains(field))return label.querySelector("span");
 return label;
}
function validField(field,key,value){
 const rule=SCHEMA[key];
 const {badInput,typeMismatch,valueMissing,rangeUnderflow,rangeOverflow}=field.validity;
 const integer=field.type==="number"&&key!=="lat"&&key!=="lon";
 const numeric=typeof value==="number";
 const outside=numeric&&(value<rule?.min||value>rule?.max);
 const invalid=badInput||typeMismatch||valueMissing||rangeUnderflow||rangeOverflow||
  (field.type==="number"&&field.value===""&&key!=="screenSeconds")||
  (numeric&&!Number.isFinite(value))||(integer&&!Number.isInteger(value))||outside;
 if(invalid)field.setAttribute("aria-invalid","true");else field.removeAttribute("aria-invalid");
 if(!invalid)return true;
 const label=field.getAttribute("aria-label")||controlLabel(field)?.textContent||rule?.label||key;
 const min=field.min||rule?.min, max=field.max||rule?.max;
 let detail="Enter a valid value.";
 if(typeMismatch)detail="Enter a full URL, including http:// or https://.";
 else if(min!==undefined&&max!==undefined&&min!==""&&max!==""){
  detail=`Enter ${integer?"a whole number":"a value"} from ${min} to ${max}.`;
 }
 msg(`${label}: ${detail}`,"err");
 return false;
}

function applySchema(){
 const cities=SCHEMA.clockZone1?.cities;
 if(record(cities)){
  const options=Object.entries(cities).sort(([,a],[,b])=>a.localeCompare(b));
  for(const key of ["clockZone1","clockZone2","clockZone3"]){
   const field=$(key);
   field.replaceChildren(new Option("Off",""),...options.map(([id,city])=>new Option(city,id)));
   field.value=CFG[key]??"";
   field.disabled=false;
  }
 }
 const groups=new Map();
 const bindings=[
  ...AUTO.map(([id,,key])=>[key,id]),
  ...EXTRA_FIELDS,
 ];
 for(const [key,id] of bindings){
  if(!own(SCHEMA,key)||!record(SCHEMA[key]))continue;
  const field=$(id), rule=SCHEMA[key], group=field.closest(".card");
  if(!groups.has(group))groups.set(group,{});
  if(own(rule,"default")){
   const defaults=groups.get(group);
   if(key==="screens"){
    defaults.screens=Object.fromEntries(dataScreens().filter(({key})=>
     typeof rule.default?.[key]==="boolean").map(({key})=>[key,rule.default[key]]));
   }else defaults[key]=rule.default;
  }
  if((field.type==="number"||field.type==="range")&&!["altMin","altMax","altBands"].includes(key)){
   const current=field.value;
   for(const bound of ["min","max"]){
    if(Number.isFinite(rule[bound]))field[bound]=rule[bound];
   }
   field.value=CFG[key]??current;
  }
  if(Number.isInteger(rule.maxLength)&&rule.maxLength>=0&&["text","url"].includes(field.type)){
   field.maxLength=rule.maxLength;
  }
  if(key==="screenSeconds"){
   for(const {key:screen} of dataScreens()){
    const duration=screenDuration(screen);
    if(Number.isFinite(rule.min))duration.min=rule.min;
    if(Number.isFinite(rule.max))duration.max=rule.max;
   }
  }
 }
 for(const [group,defaults] of groups){
  if(!Object.keys(defaults).length)continue;
  const heading=group.querySelector("h2"), controls=document.createElement("div");
  const button=document.createElement("button");
  controls.className="group-heading";
  heading.before(controls);
  button.className="sec";
  button.textContent="Reset section";
  button.setAttribute("aria-label",`Reset ${heading.textContent} section to defaults`);
  button.addEventListener("click",async()=>{
   if(!confirm(`Restore defaults for ${heading.textContent}?`))return;
   const enabled=[...group.querySelectorAll("input:enabled, select:enabled, button:enabled")];
   enabled.forEach(control=>control.disabled=true);
   try{
    const reset=flushSaves().then(()=>writeSettings(defaults));
    saveQueue=reset.catch(()=>{});
    await reset;
    fillSettings(defaults);
    $("saveState").textContent="Changes saved";
    msg("Section restored to defaults","ok");
   }catch(error){msg(error.message,"err");}
   finally{
    enabled.forEach(control=>control.disabled=false);
    if(group.closest(".tab").id===TAB)button.focus();
   }
  });
  controls.append(heading,button);
  if(own(defaults,"altBands")&&own(defaults,"altColors"))$("altDefaultsRow").classList.add("hide");
 }
 unitFields();bri();iconScaleLbl();updateAirlineLogoScale();
}

async function loadSchema(){
 try{
  const response=await fetch("/api/schema",{cache:"no-store"});
  if(!response.ok)return;
  const schema=await response.json();
  if(!record(schema))return;
  SCHEMA=schema;
  applySchema();
 }catch(error){msg("Could not load setting limits or defaults: "+error.message,"warn");}
}

const FIELD_DEFAULTS={
 showRoute:true,planeLegend:true,iss3d:true,starshipShow:0,printerActiveOnly:false,onlineMap:false,mapStyle:0,planeLakes:true,planeRangeOutline:false,planeAirports:true,planeCityNames:true,
 meteoLakes:true,meteoAirports:true,meteoCityNames:true,
 planeAirlineLogos:true,planeAirlineName:true,darkAlerts:true,planeAirlineLogoBackground:"white",
 planeLabelCallsign:true,planeLabelFlight:false,planeLabelRoute:false,planeLabelRegistration:false,
 planeLabelType:false,planeLabelAltitude:false,planeLabelSpeed:false,
 planeAirlineLogoScale:100,airportCodeFormat:"icao",nightFrom:1320,nightTo:360,darkFrom:1380,
 darkTo:360,clockFont:1,stormDbz:20,stormKm:50,planeAlertKm:5,planeAlertSec:15,
 windowWidth:90,windowKm:15,planeIconScale:100,planeSource:0,planePollSec:0,
 planeTrailMin:0,radarDensity:0,topBearing:0,clockLayout:0,dotsHide:0,planeAlertMode:0,
 usageChatGPT:true,usageOpenCode:false,usageClaude:false,tar1090Url:"",chatGPTQuotaUrl:"",claudeQuotaUrl:"",printerHost:"",watch:"",
};
function usageKeyState(){
 if(!$("openCodeKeyState"))return;
 const on=!!CFG.hasOpenCodeUsageKey;
 $("openCodeKeyState").textContent=on?COPY.openCodeKeySet:COPY.openCodeKeyNone;
 $("openCodeKeyState").className="hint "+(on?"ok":"warn");
}
async function saveUsageKey(){
 const input=$("openCodeUsageKey"), key=input.value.trim();
 if(!key){msg(COPY.openCodeKeyRequired,"warn");return;}
 try{
  const r=await api("/api/usage-key",{key});
  if(!r.ok)throw new Error(await errorText(r));
  const j=await r.json();
  CFG.hasOpenCodeUsageKey=!!j.hasOpenCodeUsageKey;
  input.value="";usageKeyState();msg(COPY.openCodeKeySaved,"ok");
 }catch(error){msg(error.message,"err");}
}
async function clearUsageKey(){
 if(!CFG.hasOpenCodeUsageKey)return;
 if(!confirm(COPY.openCodeKeyClearConfirm))return;
 try{
  const r=await api("/api/usage-key",{clear:true});
  if(!r.ok)throw new Error(await errorText(r));
  const j=await r.json();
  CFG.hasOpenCodeUsageKey=!!j.hasOpenCodeUsageKey;
  usageKeyState();msg(COPY.openCodeKeyCleared,"ok");
 }catch(error){msg(error.message,"err");}
}
function printerCodeState(){
 const on=!!CFG.hasPrinterCode;
 $("printerCodeState").textContent=on?COPY.printerCodeSet:COPY.printerCodeNone;
 $("printerCodeState").className="hint "+(on?"ok":"warn");
}
async function sendPrinterCode(body,done){
 try{
  const r=await api("/api/printer-code",body);
  if(!r.ok)throw new Error(await errorText(r));
  CFG.hasPrinterCode=!!(await r.json()).hasPrinterCode;
  $("printerCode").value="";printerCodeState();msg(done,"ok");
 }catch(error){msg(error.message,"err");}
}
$("savePrinterCode").addEventListener("click",()=>{
 const code=$("printerCode").value.trim();
 if(code)sendPrinterCode({code},COPY.printerCodeSaved);
 else msg(COPY.printerCodeRequired,"warn");
});
$("clearPrinterCode").addEventListener("click",()=>{
 if(CFG.hasPrinterCode&&confirm(COPY.printerCodeClearConfirm))sendPrinterCode({clear:true},COPY.printerCodeCleared);
});
$("saveOpenCodeKey")?.addEventListener("click",saveUsageKey);
$("clearOpenCodeKey")?.addEventListener("click",clearUsageKey);

let cartoKeyBusy=false;
function cartoKeyState(){
 const configured=!!CFG.hasCartoApiKey;
 $("cartoKeyState").textContent=configured?"CARTO key configured":"No CARTO key configured";
 $("cartoKeyState").className="hint "+(configured?"ok":"warn");
 $("cartoApiKey").disabled=cartoKeyBusy;
 $("saveCartoKey").disabled=cartoKeyBusy;
 $("clearCartoKey").disabled=cartoKeyBusy||!configured;
}
async function updateCartoKey(clear){
 if(cartoKeyBusy)return;
 const input=$("cartoApiKey"), key=input.value.trim();
 if(clear){
  if(!CFG.hasCartoApiKey||!confirm("Remove the stored CARTO Basemaps API key?"))return;
 }else if(!key){
  msg("Enter a CARTO Basemaps API key first.","warn");
  return;
 }
 cartoKeyBusy=true;
 cartoKeyState();
 try{
  const response=await api("/api/carto-key",clear?{clear:true}:{key});
  if(!response.ok)throw new Error(await errorText(response));
  const result=await response.json();
  CFG.hasCartoApiKey=!!result.hasCartoApiKey;
  input.value="";
  msg(clear?"CARTO key removed":"CARTO key saved","ok");
 }catch(error){msg(error.message,"err");}
 finally{
  cartoKeyBusy=false;
  cartoKeyState();
 }
}
$("saveCartoKey").addEventListener("click",()=>updateCartoKey(false));
$("clearCartoKey").addEventListener("click",()=>updateCartoKey(true));

const USAGE_PROVIDER_KEYS=["chatgpt","opencode","claude"];
function currentUsageOrder(){
 const wrapper=$("usageProviderCards");
 if(!wrapper)return USAGE_PROVIDER_KEYS.slice();
 const order=[...wrapper.children]
  .map(card=>card.id.replace(/^usageCard-/,""))
  .filter(key=>USAGE_PROVIDER_KEYS.includes(key));
 for(const key of USAGE_PROVIDER_KEYS)if(!order.includes(key))order.push(key);
 return order;
}
function applyUsageOrder(order=currentUsageOrder()){
 const wrapper=$("usageProviderCards");
 if(!wrapper)return;
 const ordered=[];
 for(const key of order??[])if(USAGE_PROVIDER_KEYS.includes(key)&&!ordered.includes(key))ordered.push(key);
 for(const key of USAGE_PROVIDER_KEYS)if(!ordered.includes(key))ordered.push(key);
 for(const key of ordered){const card=$("usageCard-"+key);if(card)wrapper.append(card);}
 ordered.forEach((key,index)=>{
  wrapper.querySelectorAll(`[data-usage-move="${key}"]`).forEach(button=>{
   const step=Number(button.dataset.usageStep);
   button.setAttribute("aria-disabled",String(
    (index===0&&step<0)||(index===ordered.length-1&&step>0)));
  });
 });
}
function wireUsageOrder(){
 document.querySelectorAll("[data-usage-move]").forEach(button=>{
  button.addEventListener("click",()=>{
   if(button.getAttribute("aria-disabled")==="true")return;
   const key=button.dataset.usageMove, step=Number(button.dataset.usageStep);
   const order=currentUsageOrder();
   const index=order.indexOf(key), next=index+step;
   if(index<0||next<0||next>=order.length)return;
   [order[index],order[next]]=[order[next],order[index]];
   applyUsageOrder(order);
   button.focus();
   autoSave("usageOrder",order);
  });
 });
}
wireUsageOrder();
function fillSettings(keys){
 const changed=key=>!keys||own(keys,key);
 for(const [id,,key] of AUTO){
  if(!changed(key)||key==="altMin"||key==="altMax")continue;
  const field=$(id), value=CFG[key]??SCHEMA[key]?.default??FIELD_DEFAULTS[key];
  if(field.type==="checkbox")field.checked=!!value;
  else if(field.type==="time")field.value=tStr(value);
  else if(field.type==="color")field.value=rgb565ToHex(value);
  else if(key==="topBearing")field.value=String((Math.round(value/45)%8+8)%8*45);
  else if(value!==undefined)field.value=value;
 }
 if(changed("planeAirlineLogos")||PLANE_LABEL_FIELDS.some(changed)){
  updatePlaneLabelMode(CFG.planeAirlineLogos??SCHEMA.planeAirlineLogos?.default??FIELD_DEFAULTS.planeAirlineLogos);
 }
 for(const key of ["lat","lon"]){
  if(changed(key))$(key).value=Number(CFG[key]).toFixed(4);
 }
 if(changed("nightAuto")||changed("nightSrc")){
  $("nightMode").value=String(nmVal());nightModeUi();
 }
 if(changed("screens")){
  for(const {key} of REGISTRY)screenInput(key).checked=key==="settings"||!!CFG.screens?.[key];
 }
 if(changed("screenSeconds")){
  for(const {key} of dataScreens())screenDuration(key).value=CFG.screenSeconds?.[key]||"";
 }
 if(changed("screenOrder"))applyScreenOrder(CFG.screenOrder);
 if(changed("usageOrder"))applyUsageOrder(CFG.usageOrder);
 if(changed("altBands"))BANDS_M=(CFG.altBands??[2000,6000,10000]).slice();
 if(changed("altColors")){
  (CFG.altColors??[0xF800,0xFC00,0xFFE0,0x001F]).forEach((v,i)=>$("ac"+i).value=rgb565ToHex(v));
 }
 if(changed("altMin"))FILT_FT[0]=CFG.altMin??0;
 if(changed("altMax"))FILT_FT[1]=CFG.altMax??60000;
 if(["altBands","altMin","altMax","metric"].some(changed))unitFields();
 if(changed("hasCartoApiKey"))cartoKeyState();
 deps();starshipHint();bri();iconScaleLbl();updateAirlineLogoScale();usageKeyState();printerCodeState();tabVis();
}

async function load(){
 try{
  const response=await fetch("/api/config",{cache:"no-store"});
  if(!response.ok)throw new Error(await errorText(response));
  CFG=await response.json();
  REGISTRY=(CFG.screenRegistry??[]).filter(screen=>
   Number.isInteger(screen?.id)&&typeof screen.key==="string"&&typeof screen.name==="string");
  drawRegistry();
  fillSettings();
  $("ver").textContent=CFG.version?"v"+CFG.version:"";
  $("deviceIp").textContent=CFG.ip??"";
  $("connectionMode").textContent=CFG.apMode?"Wi-Fi setup":"";
  $("cardWifi").classList.remove("hide");
  $("cardRemote").classList.toggle("hide",!!CFG.apMode);
  $("wifiSlots").classList.toggle("hide",!!CFG.apMode);
  $("wifiHintTxt").textContent=CFG.apMode?COPY.wifiHint:COPY.wifiHintSta;
  if(CFG.apMode){
   if(TAB==="tPreview")showTab("tCtl");
   scan();
  }else wifiSlots();
  pwState();wireAutoSave();rsBar(CFG);
  await status();
  await loadSchema();
 }catch(error){msg("Could not load configuration: "+error.message,"err");}
}
// Says whether a password is actually set - more use than a static sentence,
// and it is the first thing to check when /update stops asking for one.
function pwState(){
 if(!$("pwState"))return;
 const on=!!CFG.hasPassword;
 $("pwState").textContent=on?COPY.pwSet:COPY.pwNone;
 $("pwState").className="hint "+(on?"ok":"warn");
}
function bri(){$("briDayV").textContent=$("briDay").value+"%";$("briNightV").textContent=$("briNight").value+"%";}
$("briDay").addEventListener("input",bri);$("briNight").addEventListener("input",bri);
function iconScaleLbl(){$("iconScaleV").textContent=$("iconScale").value+"%";}
$("iconScale").addEventListener("input",iconScaleLbl);

async function status(){
 try{
  const response=await fetch("/api/status",{cache:"no-store"});
  if(!response.ok)return;
  const s=await response.json();
  drawScrBtns(s.screen,s.enabled);
  if(!$("displayBtn").disabled)showDisplay(s.displayOn!==false);
  rsBar(s);
  if(!CFG.apMode&&$("wifiNow")) $("wifiNow").textContent=COPY.wifiNow+" "+s.ssid+".";
  const hasR=(s.range&&s.range.length>0);
  $("rangeNow").textContent=hasR?s.range:"–";
  $("rMinus").disabled=!hasR;$("rPlus").disabled=!hasR;
   const rows=[["IP address",s.ip],["Wi-Fi",s.ssid+" ("+s.rssi+" dBm)"],["Uptime",s.uptime],
   ["Free internal memory",s.heap+" B"],["Free external memory",s.psram+" B"],["Last restart reason",s.resetReason],
   ["Aircraft feed",s.adsb],["Weather radar",s.radar],[COPY.scrForecast,s.forecast],
  [COPY.stormSt,s.storm],[COPY.planeWatchSt,s.planeWatch],[COPY.routeSt,s.route],
  ["ISS position",s.issPosition],["ISS docking",s.issDocking],["Printer",s.printer],
  ["Starship",s.starship],
  [COPY.timezone,s.timezone],
  ["Firmware","v"+s.version],[COPY.board,s.board]];
  const table=document.createElement("tbody");
  for(const [label,value] of rows){
   const row=table.insertRow(), heading=document.createElement("th");
   heading.scope="row";heading.textContent=label;
   row.append(heading);
   row.insertCell().textContent=value??"–";
  }
  $("statusTab").replaceChildren(table);
 }catch(e){}
}
setInterval(status,10000);

// The admin password has its own endpoint and its own button: it is never
// sent with Save, so a typo in the field that unlocks a reset cannot end up
// as the new password.
async function changePw(){
 const n=$("newPass").value,n2=$("newPass2").value;
 if(n!==n2){msg(COPY.pwMismatch,"warn");return;}
 if(!n&&!confirm(COPY.pwOffConfirm))return;
 try{const r=await api("/api/password",{password:$("pwCur").value,newPassword:n});
  if(r.ok){const j=await r.json();CFG.hasPassword=!!j.hasPassword;pwState();
   ["pwCur","newPass","newPass2"].forEach(i=>$(i).value="");
   msg(j.hasPassword?COPY.pwChanged:COPY.pwRemoved,"ok");}
  else msg(await errorText(r),"err");
 }catch(e){msg(COPY.failed,"err")}
}
async function scan(){
 const select=$("ssid"), selected=select.value;
 select.disabled=true;
 select.replaceChildren(new Option("Scanning…",""));
 try{
  const response=await fetch("/api/scan",{cache:"no-store"});
  if(!response.ok)throw new Error(await errorText(response));
  const list=await response.json();
  select.replaceChildren(...list.map(({ssid,rssi})=>new Option(`${ssid} (${rssi} dBm)`,ssid)));
  if(!list.length)select.append(new Option("No networks found",""));
  if(list.some(n=>n.ssid===selected))select.value=selected;
  $("ssidList").replaceChildren(...list.map(({ssid})=>new Option(ssid,ssid)));
 }catch(error){
  select.replaceChildren(new Option("Scan failed",""));
  msg(error.message,"err");
 }finally{select.disabled=false;}
}
// The three remembered networks. Passwords never come back from the device,
// so an empty field means "keep what is stored" and the placeholder says
// whether there is anything stored.
function wifiSlots(){
 (CFG.wifi||[]).forEach((w,i)=>{if(!$("ws"+i))return;$("ws"+i).value=w.ssid||"";$("wp"+i).value="";
  $("ws"+i).placeholder=COPY.ssidPh;$("wp"+i).placeholder=w.hasPass?COPY.passStored:COPY.passNone;});
}
async function saveWifiList(){
 const nets=[0,1,2].map(i=>({ssid:$("ws"+i).value.trim(),pass:$("wp"+i).value}));
 try{const r=await fetch("/api/wifilist",{method:"POST",headers:{"Content-Type":"application/json"},body:JSON.stringify({nets})});
 msg(r.ok?COPY.saved:COPY.failed,r.ok?"ok":"err");
 if(r.ok){const c=await(await fetch("/api/config")).json();CFG.wifi=c.wifi;wifiSlots();}}catch(e){msg(COPY.failed,"err")}
}
// Use the rows of the legend sprite in the same order as PlaneIconKind.
const ICONS=["icGeneric","icLight","icTwinprop","icBizjet","icRegional","icNarrow","icWide","icQuad",
 "icMiltrans","icFreighter","icFighter","icHeli","icTilt","icGlider","icBalloon","icDrone",
 "icA319","icA320","icA321","icB737","icB738","icB739","icA330","icA350","icA380","icNoTrack"];
function iconLegend(){
 const legend=$("iconLegend");
 legend.replaceChildren();
 ICONS.forEach((key,i)=>{
  const row=document.createElement("div"), icon=document.createElement("span");
  row.className="chk";icon.className="plane-symbol";
  icon.style.backgroundPosition=`0 ${-42*i}px`;
  icon.setAttribute("aria-hidden","true");
  row.append(icon,COPY[key]);
  legend.append(row);
 });
}
function updateAirlineLogoScale(){
 $("planeAirlineLogoScaleV").textContent=$("planeAirlineLogoScale").value+"%";
}
async function saveWifi(){
 const select=$("ssid");
 if(select.disabled||!select.value){msg("Choose a Wi-Fi network first.","warn");return;}
 try{
  const response=await api("/api/wifi",{ssid:select.value,pass:$("wpass").value});
  if(!response.ok)throw new Error(await errorText(response));
  msg(COPY.saved,"ok");
 }catch(error){msg(error.message,"err");}
}
async function geo(){
 const q=$("q").value.trim();if(!q)return;msg(COPY.searching);
 $("geoRow").classList.add("hide");$("geoSel").replaceChildren();
 try{
  const response=await fetch("/api/geocode?q="+encodeURIComponent(q));
  if(!response.ok)throw new Error(await errorText(response));
  const list=await response.json();
  if(!list.length){msg(COPY.nothing,"warn");return;}
  $("geoSel").replaceChildren(...list.map(c=>new Option(c.name+(c.country?", "+c.country:""),`${c.lat},${c.lon}`)));
  $("geoRow").classList.remove("hide");
  msg("");pickCity();
 }catch(error){msg(error.message,"err");}
}
function pickCity(){const v=$("geoSel").value.split(",");$("lat").value=(+v[0]).toFixed(4);$("lon").value=(+v[1]).toFixed(4);saveLoc();}

const review=$("importReview");
let importToken=0, importConfig=null, importApplying=false;
function importFeedback(text,type){
 $("importResult").textContent=text;
 $("importResult").className=type||"";
}
function sameValue(before,after){
 if(Array.isArray(after))return Array.isArray(before)&&JSON.stringify(before)===JSON.stringify(after);
 return before===after;
}
function summarizeImport(config){
 const settings=new Set([
  ...Object.keys(SCHEMA),...AUTO.map(([, ,key])=>key),...EXTRA_FIELDS.map(([key])=>key),
  "planeAlertDetail","windowAz",
 ]);
 const changes=$("importChanges");
 changes.replaceChildren();
 let compared=0, changed=0;
 for(const [key,value] of Object.entries(config)){
  if(!settings.has(key))continue;
  const label=SCHEMA[key]?.label||key;
  if((key==="screens"||key==="screenSeconds")&&record(value)){
   for(const {key:screen,name} of dataScreens()){
    if(!own(value,screen))continue;
    compared++;
    if(sameValue(CFG[key]?.[screen],value[screen]))continue;
    const item=document.createElement("li");
    const state=key==="screens"?(value[screen]?"enabled":"disabled"):(value[screen]?`${value[screen]} s`:"default interval");
    item.textContent=`${name}: ${state}`;
    changes.append(item);changed++;
   }
  }else{
   compared++;
   if(sameValue(CFG[key],value))continue;
   const item=document.createElement("li");
   item.textContent=label;
   changes.append(item);changed++;
  }
 }
 return {compared,changed};
}
async function importCfg(el){
 const file=el.files[0];
 if(!file)return;
 el.value="";
 const token=++importToken;
 importConfig=null;
 $("importChanges").replaceChildren();
 $("importFile").textContent=file.name;
 $("importApply").classList.add("hide");
 $("importPasswordRow").classList.add("hide");
 $("importCancel").textContent="Close";
 importFeedback("Validating…");
 review.showModal();
 try{
  let config;
  try{config=JSON.parse(await file.text());}catch(e){throw new Error("The file is not valid JSON.");}
  if(!record(config))throw new Error("Choose a JSON file containing a settings object.");
  await flushSaves();
  if(token!==importToken)return;
  const response=await api("/api/validate",{config});
  const result=await response.json().catch(()=>null);
  if(token!==importToken)return;
  if(!response.ok||result?.ok!==true)throw new Error(await errorText(response,result));
  const {compared,changed}=summarizeImport(config);
  if(!compared){importFeedback("The file contains no importable settings.","warn");return;}
  if(typeof config.version==="string")$("importFile").textContent=`${file.name} · firmware ${config.version}`;
   const summary=changed===1?"1 setting will change.":`${changed} settings will change.`;
   importFeedback(changed?summary:"No settings will change.");
  importConfig=config;
  $("importCancel").textContent="Cancel";
  $("importApply").classList.remove("hide");
  $("importPasswordRow").classList.toggle("hide",!CFG.hasPassword);
  $("importPassword").value=$("adminPass").value;
 }catch(error){
  if(token===importToken)importFeedback(error.message,"err");
 }
}
$("importApply").addEventListener("click",async()=>{
 if(!importConfig||importApplying)return;
 importApplying=true;
 $("importApply").disabled=$("importCancel").disabled=true;
 importFeedback("Importing settings…");
 try{
  const response=await api("/api/import",{password:$("importPassword").value,config:importConfig});
  if(!response.ok)throw new Error(await errorText(response));
  review.close();
  msg("Settings imported","ok");
  rsWait();
 }catch(error){importFeedback(error.message,"err");}
 finally{
  importApplying=false;
  $("importApply").disabled=$("importCancel").disabled=false;
 }
});
review.addEventListener("cancel",event=>{if(importApplying)event.preventDefault();});
review.addEventListener("close",()=>{
 importToken++;importConfig=null;$("importPassword").value="";
});
async function doReboot(){restartNow();}
async function doReset(){
 if(!confirm(COPY.confirmReset))return;
 try{
  await flushSaves();
  const r=await api("/api/reset",{password:$("adminPass").value});
  if(!r.ok)throw new Error(await errorText(r));
  msg(COPY.saved,"ok");
 }catch(error){msg(error.message,"err");}
}
document.querySelectorAll(".row > label:not([for],.chk)").forEach(label=>{
 const field=label.parentElement.querySelector(":scope > input, :scope > select");
 if(field?.id)label.htmlFor=field.id;
});
applyCopy();
for(const button of $("tabs").children){
 prependIcon(button,NAV_ICONS[button.dataset.tab],"nav-icon");
}
prependIcon($("previewSave"),"M12 3v12m-5-5 5 5 5-5M4 16v4h16v-4","action-icon");
load();
