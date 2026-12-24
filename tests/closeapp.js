// "Show it on the PC" and "Close it" of the program lists, on a small window of our own (valkyr-try.exe, two seconds in a corner of the screen).
const cp=require('child_process'),P=require('./phone.js'),{exe,dir,sleep,next,check}=P,own=process.argv[2];
(async()=>{const wait=next(),pc=cp.spawn(exe,[],{cwd:dir,stdio:'ignore'});process.on('exit',()=>pc.kill());const l=await Promise.race([wait,sleep(15000)]);if(!l)process.exit(1);
 const w=cp.spawn(own,[],{stdio:['ignore','pipe','ignore']});let out='',gone=false;w.stdout.on('data',d=>out+=d);w.on('exit',()=>gone=true);await sleep(700);
 l.send({t:'sub',ms:1000,fps:0,mix:0,ag:0,vm:0,top:'load',net:0});let r=null;for(let i=0;i<8&&!r;i++){const m=await l.wait(m=>m.t=='top'&&m.k=='load',4000);r=m&&m.a.find(x=>/valkyr-try/i.test(x[0]));}check('our own window is in the list',r,r&&r.join(' '));
 if(r){let d=l.wait(m=>m.t=='done'&&m.n==901,4000);l.send({t:'app',id:r[1],do:'front',n:901});let a=await d;await sleep(400);check('show it on the PC',a&&a.ok&&/front/.test(out),JSON.stringify(a)+' '+out.trim());
  d=l.wait(m=>m.t=='done'&&m.n==902,6000);l.send({t:'app',id:r[1],do:'close',n:902});a=await d;await sleep(600);check('close it: asked kindly, saved first',a&&a.ok&&gone&&/asked/.test(out),JSON.stringify(a)+' '+out.trim());
  d=l.wait(m=>m.t=='done'&&m.n==903,6000);l.send({t:'app',id:r[1],do:'close',n:903});a=await d;check('a second time it says that it is not running',a&&!a.ok,JSON.stringify(a));
  d=l.wait(m=>m.t=='done'&&m.n==904,6000);l.send({t:'app',id:'x:C:\\Windows\\explorer.exe',do:'nonsense',n:904});a=await d;check('nothing else is possible',a,JSON.stringify(a));}
 if(!gone)w.kill();l.send({t:'bye'});await sleep(300);console.log(P.bad?P.bad+' FAILED':'ALL PASSED');process.exit(P.bad?1:0);})();
