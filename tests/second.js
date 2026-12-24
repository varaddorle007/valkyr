// Checks the talk about "the phone is a second monitor", with the driver played by the test build: nothing is downloaded or installed, the first screen stands in for the second one.
// Usage: node second.js [0|2|3]   0: not set up yet, then the owner says yes. 2: a PC that has no driver (ARM). 3: the owner says no
const P=require('./phone.js'),{exe,dir,data,sleep,check,next}=P,cp=require('child_process'),fs=require('fs'),path=require('path'),how=process.argv[2]||'0';
(async()=>{let wait=next();const pc=cp.spawn(exe,[],{cwd:dir,stdio:'ignore',env:{...process.env,DH_SECOND:how==='3'?'0':how,DH_NO:how==='3'?'1':''}});const stop=()=>{try{cp.execSync('taskkill /F /T /PID '+pc.pid,{stdio:'ignore'});}catch(e){}};process.on('exit',stop);const l=await Promise.race([wait,sleep(15000)]);if(!l){console.log('no connection');process.exit(1);}
 setInterval(()=>l.send({t:'ping'}),2500);const ask={t:'screen',w:1816,h:864,fps:30,m:0,ext:1};
 let m=await l.ask(ask,x=>x.t=='noext');check('not possible yet: says so',m&&m.st==(how==='2'?2:0),m&&m.st);if(how==='2')return end();
 const st=[];l.sub.push({f:x=>{if(x.t=='scr2'&&x.st>0)st.push(x.st);return false;},r(){}});m=await l.ask({t:'allowscr'},x=>x.t=='scr2'&&'ok' in x,15000);
 check('says how far it is: fetching, then waiting for the owner',st.join()=='1,2',st.join());if(how==='3'){check('the owner said no: says why',m&&m.ok==0&&/was told no/.test(m.e),m&&m.e);return end();}check('set up',m&&m.ok==1);
 for(const [w,h] of [[1816,864],[1512,720]]){wait=next();l.send({...ask,w,h});const s=await Promise.race([wait,sleep(8000)]);check('the screen connects',s&&s.screen);if(!s)break;const v=await s.wait(x=>x.t=='vid',9000);check('it is the second monitor, '+w+'x'+h,v&&v.ext==1&&v.w<=w&&v.h<=h,v&&v.w+'x'+v.h+' video chip '+v.hw);check('called "This phone"',v&&JSON.stringify(v.l).includes('This phone'));
  const p=await s.wait(x=>x.t=='blob',5000);check('a picture comes',p);if(w<1600){s.send({t:'bye'});check('ends after "bye"',await Promise.race([s.closed.then(()=>1),sleep(4000)]));}}
 wait=next();l.send({...ask,ext:0});const s=await Promise.race([wait,sleep(8000)]),v=s&&await s.wait(x=>x.t=='vid',9000);check('a copy is still a copy',v&&v.ext==0&&!JSON.stringify(v.l).includes('This phone'));s&&s.send({t:'bye'});end();
 function end(){console.log(P.bad?P.bad+' FAILED':'ALL PASSED');process.exit(P.bad?1:0);}})();
