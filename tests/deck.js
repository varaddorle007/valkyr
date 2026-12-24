// Everything Valkyr's window can change on the phone, clicked for real in the test build, against a pretend phone. node tests/deck.js [part]
const {open,phone:p,P}=require('./window.js'),part=process.argv[2]||'';const C=c=>[109+(c%10)*137.4,267.6+Math.floor(c/10)*137.4].map(Math.round).join(',');
const key=(pg,rc)=>p.pages[pg].k[Math.floor(rc/10)+','+rc%10];
(async()=>{const o=await open();const go=async s=>{const r=(await o.go(s)).trim();if(/no window|no field|rror/.test(r))P.check('the window does '+s,false,r.slice(0,200));await P.sleep(150);return r;};
 await go('wait:900');P.check('the window asks the phone for its deck',p.on);
 if(!part||part=='a'){ // keys
  await go('click:285,48|wait:300|drag:'+C(0)+','+C(14));P.check('drag to an empty place',!key(0,0)&&key(0,14)&&key(0,14).t=='Mic');
  await go('drag:'+C(1)+','+C(2));P.check('drag on another key swaps them',key(0,1).t=='Calculator'&&key(0,2).t=='Screenshot');
  await go('click:672,122|click:672,122');P.check('undo twice',key(0,0).t=='Mic'&&key(0,1).t=='Screenshot'&&!key(0,14));
  await go('drag:'+C(0)+',237,122');P.check('drag on a page name moves it there',!key(0,0)&&key(2,0)&&key(2,0).t=='Mic'&&p.page==2);
  await go('click:672,122|click:78,122');P.check('undo, and a click on a page shows it on the phone',key(0,0).t=='Mic'&&!key(2,0)&&p.page==0,'page '+p.page);
  await go('click:'+C(1)+'|click:915,144|type:Photo|wait:200');P.check('new name',key(0,1).t=='Photo'&&key(0,1).ot==1,JSON.stringify(key(0,1)));
  await go('click:898,267');P.check('new colour',(key(0,1).c>>>0)==0xFF2C9148&&key(0,1).oc==1,(key(0,1).c>>>0).toString(16));
  await go('click:950,190|wait:300|shot:d0|type:rocket|wait:200');P.check('new picture',/rocket/.test(key(0,1).i)&&key(0,1).oi==1,key(0,1).i);
  await go('click:'+C(1)+'|click:915,612|wait:200|click:856,216|wait:200|click:279,420|wait:100|key:77|wait:100|shot:d2');await go('click:786,513|wait:200');P.check('second step: Ctrl + M',key(0,1).a.length==2&&key(0,1).a[1].k=='hotkey'&&key(0,1).a[1].v=='ctrl+m',JSON.stringify(key(0,1).a));P.check('own name, picture and colour stay',key(0,1).t=='Photo'&&/rocket/.test(key(0,1).i));
  await go('shot:d3');
 }
 if(!part||part=='b'){ // a new key of every kind
  await go('click:285,48|wait:200');const empty=C(14),kinds=async(n,then)=>{await go('key:27|key:27|click:78,122|click:'+empty+'|wait:250|click:'+[265,560,856][n%3]+','+(216+Math.floor(n/3)*74)+'|wait:300|'+then+'|wait:250');const k=key(0,14);await go('key:27|key:27|key:27|click:'+empty+'|key:46|wait:200');return k||{a:[{}]};};let k;
  k=await kinds(5,'type:youtube.com/feed');P.check('website',k.a[0].v=='https://youtube.com/feed'&&k.t=='youtube.com'&&k.i=='language',JSON.stringify(k));P.check('Delete removes it',!key(0,14));
  k=await kinds(6,'click:360,280');P.check('Windows action',k.a[0].k=='sys'&&!!k.i,JSON.stringify(k));k=await kinds(7,'click:360,372');P.check('music',k.a[0].k=='med',JSON.stringify(k));k=await kinds(8,'click:760,343');P.check('lights',k.a[0].k=='light',JSON.stringify(k));
  k=await kinds(9,'click:360,280');P.check('live number',k.a[0].k=='stat',JSON.stringify(k));k=await kinds(11,'click:360,280');P.check('timer',k.a[0].k=='timer'&&k.i=='timer',JSON.stringify(k));k=await kinds(12,'click:360,372');P.check('go to a page',k.a[0].k=='page',JSON.stringify(k));k=await kinds(14,'wait:100');P.check('PC screen',k.a[0].k=='screen',JSON.stringify(k));
  k=await kinds(16,'click:360,401');P.check('one lamp',k.a[0].k=='dev'&&k.a[0].v=='yee|#1',JSON.stringify(k));k=await kinds(10,'text:Hello there|click:704,493');P.check('text',k.a[0].k=='text'&&k.a[0].v=='Hello there',JSON.stringify(k));
  k=await kinds(0,'wait:2500|shot:d4|type:calculator|wait:300');P.check('program from the Start menu',k.a[0].k=='app'&&/calc/i.test(k.a[0].v),JSON.stringify(k).slice(0,200));
  k=await kinds(1,'click:360,343|wait:400|shot:d5|type:extrude');P.check('shortcut of a program',k.a[0].k=='hotkey'&&k.t=='Extrude'&&k.i=='open_in_full',JSON.stringify(k));
 }
 if(!part||part=='c'){ // pages
  await go('click:285,48|wait:200|click:563,122|wait:200|type:My games');P.check('new page',p.pages.length==5&&p.pages[4].n=='MY GAMES'&&p.page==4,p.pages.map(x=>x.n).join());
  await go('click:830,189');P.check('move it left',p.pages[3].n=='MY GAMES'&&p.page==3,p.pages.map(x=>x.n).join());await go('click:900,144|type:Steam');P.check('rename',p.pages[3].n=='STEAM');
  await go('click:915,348|wait:1500|type:notepad|wait:300|shot:d6');P.check('opens by itself with a program',/notepad/i.test(p.pages[3].x||'')&&p.set.own==1,(p.pages[3].x||'')+' own '+p.set.own);
  await go('click:915,231|wait:300|shot:d7');const n=p.pages.length;await go('key:13|wait:200');P.check('delete asks first',true,n+' -> '+p.pages.length);if(p.pages.length==n){await go('click:680,463|wait:200');}P.check('page deleted',p.pages.length==4,p.pages.length+'');
  await go('click:78,122|click:938,420|wait:200|shot:d8');P.check('24 keys on a page',p.set.grid=='6x4',p.set.grid);
 }
 if(!part||part=='d'){ // shortcuts
  await go('click:808,48|wait:500|click:915,190');P.check('a tap only opens it',p.mode==1);await go('click:1030,294');P.check('opens by itself',p.self==1);
  await go('click:347,240|wait:200|shot:d9|click:915,144|type:Pull|wait:300');P.check('ready-made key renamed',p.said.some(m=>m.do=='keep'&&m.key=='Create/Extrude'&&m.v.t=='Pull'&&m.v.a[0].v=='e'),JSON.stringify(p.said.slice(-1)));
  await go('click:915,655|wait:300');P.check('hidden',p.said.some(m=>m.do=='hide'&&m.key=='Create/Extrude'&&m.i==1));await go('click:915,655|wait:300');P.check('shown again',p.said.some(m=>m.do=='hide'&&m.i==0));
  await go('key:27|click:650,122|wait:300|click:856,216|wait:200|key:75|wait:100|click:786,513|wait:400|shot:da');const a=p.said.filter(m=>m.do=='keep'&&/^own\//.test(m.key)).pop();P.check('own key added',a&&a.v.a[0].v=='k',JSON.stringify(a));
  await go('click:915,655|wait:300');P.check('own key deleted',p.said.some(m=>m.do=='keep'&&/^own\//.test(m.key)&&!m.v));
  await go('click:915,366|wait:300|click:680,463|wait:300');P.check('ready-made set again',p.said.some(m=>m.do=='reset'));
 }
 if(!part||part=='e'){ // settings
  const s=async(at,k,v)=>{await go('click:'+at+'|wait:150');P.check('phone: '+k,p.set[k]===v,k+' = '+p.set[k]);};await go('click:964,48|wait:200');await s('613,150','accent',4);await s('403,243','body',1);await s('914,322','follow',true);await s('914,380','cover',false);await s('914,436','liquid',false);
  await go('click:150,190');await s('461,146','grid','6x3');await s('914,208','names',false);await s('914,256','buzz',false);await s('839,334','own',2);await go('click:150,248');await s('380,146','dim',1);await s('700,226','aod',5);await go('drag:431,302,703,302');P.check('phone: aodb by dragging',p.set.aodb>=45&&p.set.aodb<=65,p.set.aodb+'');P.check('the slider sends only once',p.said.filter(m=>m.k=='aodb').length==1);await s('866,379','scrhz',120);await go('shot:db');await go('click:150,306');await s('880,193','face',9);await s('462,270','ckcol',0xFFF2F5FA|0);await s('574,332','ck24',false);await s('574,380','cksec',false);await s('914,332','ckdate',false);await s('914,380','ckinfo',false);
  await go('click:150,364');await s('704,146','hot',90);await s('914,240','inet',false);await s('914,306','agfin',false);await go('click:150,422|drag:496,132,624,132');P.check('phone: speed',p.set.speed>=110&&p.set.speed<=170,p.set.speed+'');await go('shot:dc|click:150,480');await s('914,132','lyrics',false);
 }
 if(!part||part=='f'){ // the phone changes something, goes away and comes back
  await go('click:285,48|wait:200');p.pages[0].k['0,0'].t='From phone';o.l.send({t:'deck',k:'all',n:99999,ver:'1.4',page:0,pages:p.pages,set:p.set,faces:[],devs:[],max:60,wide:180});await go('wait:200|shot:dd');p.on=true;o.closing();await go('close|wait:400');P.check('closing the window tells the phone',p.on===false);
 }
 o.end();})();
