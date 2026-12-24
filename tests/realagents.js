// Shows how well the PC program reads the agents that really run on this PC. Only counts and states are printed, never what they talk about. Nothing is changed.
// Usage: node realagents.js [seconds]
const cp=require('child_process'),P=require('./phone.js'),{exe,dir,sleep,next}=P;
(async()=>{const w=next(),pc=cp.spawn(exe,[],{cwd:dir,stdio:'ignore'});process.on('exit',()=>pc.kill());const l=await Promise.race([w,sleep(15000)]);if(!l)process.exit(1);const t0=Date.now();l.send({t:'sub',ms:0,fps:0,mix:0,ag:1});let seen=0;const e=t0+(+process.argv[2]||12)*1000;let last=null,first=0;
 while(Date.now()<e){await sleep(100);const m=l.msgs.filter(m=>m.t==='agents').slice(-1)[0];if(m&&!first){first=Date.now()-t0;console.log('first list after',first,'ms');}if(m&&!m.l.some(a=>a.cnt)&&!seen){seen=Date.now()-t0;console.log('all tokens counted after',seen,'ms');}last=m;}
 console.log('messages',l.msgs.filter(m=>m.t==='agents').length,'biggest',Math.max(...l.msgs.filter(m=>m.t==='agents').map(m=>JSON.stringify(m).length)),'hooks',JSON.stringify(last.hk));
 const x=s=>s?'yes('+s.length+')':'-';for(const a of last.l)console.log(a.k.padEnd(11),'state',a.st,'title',x(a.n),'folder',x(a.dir),'model',a.m||'-',a.ef,'doing',x(a.w),'prompt',x(a.u),'answer',x(a.r),'subs',a.sr+'+'+a.sd,'tokens',JSON.stringify(a.tk),'sub-tokens',JSON.stringify(a.stk),'context',a.ctx+'/'+a.cmax,'waits',a.wk,'tty',a.tty,'ide',a.ide,'ctx%',a.cp,'asks',x(a.tq),/^p\d/.test(a.id)?'NO TALK YET':'',a.subs?'log '+a.log.length+' subs '+a.subs.length:'');
 process.exit(0);})();
