// node render.mjs <out-ordner> [--w 1920 --h 1080 --sub 6 --frames 0,50,100 | --from 0 --to 739]
import {createRequire} from 'module';import http from 'http';import fs from 'fs';import path from 'path';
const req=createRequire(import.meta.url);let chromium;try{({chromium}=req('playwright'));}catch{({chromium}=req('/opt/node22/lib/node_modules/playwright'));}
const out=process.argv[2],arg=(k,d)=>{const i=process.argv.indexOf('--'+k);return i<0?d:process.argv[i+1];};
const dir=import.meta.dirname,threeDir=path.join(process.env.THREE_DIR||path.join(dir,'node_modules/three'),'build');
fs.mkdirSync(out,{recursive:true});
const srv=http.createServer((q,r)=>{const n=path.basename(q.url.split('?')[0])||'index.html';const f=n.startsWith('three.')?path.join(threeDir,n):path.join(dir,n);
  if(!fs.existsSync(f)){r.writeHead(404);return r.end();}r.writeHead(200,{'content-type':n.endsWith('.js')?'text/javascript':'text/html'});r.end(fs.readFileSync(f));}).listen(0);
const b=await chromium.launch({args:['--use-gl=angle','--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist']});
const p=await b.newPage();p.on('console',m=>{const t=m.text();if(!/GPU stall|GL Driver/.test(t))console.log(t.slice(0,1500));});p.on('pageerror',e=>console.log('ERR',e.message));p.setDefaultTimeout(0);
await p.goto(`http://localhost:${srv.address().port}/index.html?w=${arg('w',1920)}&h=${arg('h',1080)}&sub=${arg('sub',6)}`);
await p.waitForFunction('window.ready',null,{timeout:120000});const total=await p.evaluate('TOTAL');
const list=arg('frames')?arg('frames').split(',').map(Number):Array.from({length:(+arg('to',total))-(+arg('from',0))},(_,i)=>i+(+arg('from',0)));
console.log('total',total);
for(const n of list){const f=path.join(out,String(n).padStart(5,'0')+'.jpg');if(fs.existsSync(f)&&!arg('frames'))continue;const t=Date.now();const d=await p.evaluate(n=>frame(n),n);
  fs.writeFileSync(f+'.tmp',Buffer.from(d.split(',')[1],'base64'));fs.renameSync(f+'.tmp',f);if(arg('frames')||n%25===0)console.log(n,Date.now()-t+'ms');}
await b.close();srv.close();
