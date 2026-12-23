// Real two-finger touches on the virtual phone (screen held sideways). Usage: node tests/fingers.js
const cp=require('child_process'),adb=process.env.LOCALAPPDATA+'\\Android\\Sdk\\platform-tools\\adb.exe';const zz=ms=>Atomics.wait(new Int32Array(new SharedArrayBuffer(4)),0,0,ms);
const X=v=>Math.round((1080-v)*32767/1080),Y=v=>Math.round(v*32767/2400);const send=(...e)=>{const o=cp.execFileSync(adb,['-s','emulator-5580','emu','event','send',...e.flat(),'EV_SYN:0:0'],{encoding:'utf8',windowsHide:true}).trim();if(!/^OK/m.test(o))console.log(o);};
const at=(s,x,y)=>['EV_ABS:ABS_MT_SLOT:'+s,'EV_ABS:ABS_MT_TRACKING_ID:'+(s+1),'EV_ABS:ABS_MT_POSITION_X:'+X(y),'EV_ABS:ABS_MT_POSITION_Y:'+Y(x),'EV_ABS:ABS_MT_PRESSURE:400'],up=s=>['EV_ABS:ABS_MT_SLOT:'+s,'EV_ABS:ABS_MT_PRESSURE:0','EV_ABS:ABS_MT_TRACKING_ID:-1'];
for(let i=0;i<(+process.argv[2]||1);i++){console.log('two-finger tap');const t0=Date.now();send(at(0,600,400),at(1,800,400));const t1=Date.now();send(up(0),up(1));console.log('  '+(Date.now()-t1)+' ms');zz(700);}if(process.argv[2])process.exit();
console.log('two-finger scroll');send(at(0,600,300),at(1,800,300));for(let i=1;i<=6;i++)send(at(0,600,300+i*40),at(1,800,300+i*40));send(up(0),up(1));zz(900);
console.log('tap, hold and drag');send(at(0,600,400));send(up(0));send(at(0,600,400));for(let i=1;i<=5;i++)send(at(0,600+i*40,400));send(up(0));zz(500);
