// Two-finger pinch on the virtual phone (held sideways). node tests/pinch.js <centre x> <centre y> <from> <to>   (distance of the fingers in pixels)
const cp=require('child_process'),adb=process.env.LOCALAPPDATA+'\\Android\\Sdk\\platform-tools\\adb.exe',[cx,cy,a,b]=process.argv.slice(2).map(Number);
const X=v=>Math.round((1080-v)*32767/1080),Y=v=>Math.round(v*32767/2400),send=(...e)=>cp.execFileSync(adb,['-s','emulator-5580','emu','event','send',...e.flat(),'EV_SYN:0:0'],{windowsHide:true});
const at=(s,x,y)=>['EV_ABS:ABS_MT_SLOT:'+s,'EV_ABS:ABS_MT_TRACKING_ID:'+(s+1),'EV_ABS:ABS_MT_POSITION_X:'+X(y),'EV_ABS:ABS_MT_POSITION_Y:'+Y(x),'EV_ABS:ABS_MT_PRESSURE:400'],up=s=>['EV_ABS:ABS_MT_SLOT:'+s,'EV_ABS:ABS_MT_PRESSURE:0','EV_ABS:ABS_MT_TRACKING_ID:-1'];
for(let i=0;i<=8;i++){const d=(a+(b-a)*i/8)/2;send(at(0,cx-d,cy),at(1,cx+d,cy));}send(up(0),up(1));
