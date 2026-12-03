import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
import cp from 'node:child_process';

const root = 'C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research';
const game = 'C:/Games/NFSU Graphics Menu Test';
const util = path.join(root, 'NikkiInspect/MustangMeshIsolation');
const output = path.join(root, 'CarStoreAddonPrototype/artifacts/Mustang');
const old = {
  exe: '35654F401383BE9AF0DBFF0D11A92220A17579A01030005DE6943E63E03F460F',
  global: '9F18A3E2C24FF86866A4D9CC49133C56744DA1FDD1243EE3939D31959D4D8CAD',
  geometry: 'DD14FB5A535E2745D78203E64C6656B4BE31DE867B957929D77DDCEF156CEE93',
  texture: 'B9AFC3AC93CF2F77EA9271A573CEE8927F0E46F5E659A2B5BA79550E508E5B12',
  sentraGeometry: '8C8995CF28BFE75DAD0F5B00B271ABB6AD506970F6D27DFBE99D20C6FDDF5CD4',
};
const sha = b => crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
const need = (ok,msg) => { if (!ok) throw Error(msg); };
const word = (b,o) => b.readUInt32LE(o);
const hex = n => n.toString(16).toUpperCase().padStart(8,'0');
const binHash = s => { let h=0xFFFFFFFF; for (const c of s) h=(Math.imul(h,33)+c.charCodeAt(0))>>>0; return h; };
function chunks(b,start,end) { const arr=[]; for(let p=start;p<end;){need(p+8<=end,'truncated chunk');const size=word(b,p+4);need(size<=end-p-8,'invalid chunk');arr.push({id:word(b,p),p,size});p+=size+8;}return arr; }
function entries(b) { need(word(b,0)===0x80134000,'geometry header');const top=chunks(b,8,word(b,4)+8);const tab=top.find(c=>c.id===0x80134001);need(!!tab,'geometry table');const sub=chunks(b,tab.p+8,tab.p+8+tab.size);const hs=sub.find(c=>c.id===0x00134003),os=sub.find(c=>c.id===0x00134004);need(hs.size/8===os.size/20,'index sizes');const arr=[];for(let i=0;i<hs.size/8;i++){let hp=hs.p+8+8*i,op=os.p+8+20*i,key=word(b,hp),mp=word(b,op+4),mesh=top.find(c=>c.p===mp);need(mesh && mesh.size+8===word(b,op+8) && word(b,op)===key,'mesh index');const head=chunks(b,mp+8,mp+8+mesh.size).find(c=>c.id===0x00134011);need(head && head.size===176,'mesh header');const name=b.subarray(head.p+8+148,head.p+8+176).toString('ascii').split('\0')[0];arr.push({key,name,hp,op,mp,head:head.p,flag:word(b,hp+4),offset:mp,length:word(b,op+8),tail:Buffer.from(b.subarray(op+12,op+20))});}return {arr,hs,os};}
function compileDbTool() {
  const dot=path.join(root,'dotnet-x86/dotnet.exe');
  const sdk=path.join(root,'dotnet-x86/sdk/3.1.426/Roslyn/bincore/csc.dll');
  const refdir=path.join(root,'dotnet-x86/packs/Microsoft.NETCore.App.Ref/3.1.0/ref/netcoreapp3.1');
  const lib='C:/Games/NFS Addon/Binary/Binary_v2.8.3';
  const refs=fs.readdirSync(refdir).filter(n=>n.endsWith('.dll')).map(n=>'-r:'+path.join(refdir,n));
  for(const n of ['Nikki.dll','CoreExtensions.dll'])refs.push('-r:'+path.join(lib,n));
  const dll=path.join(util,'MustangMeshIsolation.dll');
  const c=cp.spawnSync(dot,[sdk,'-nologo','-platform:x86','-target:exe','-out:'+dll,...refs,path.join(util,'Program.cs')],{encoding:'utf8',timeout:120000});
  need(c.status===0,'C# compile: '+c.stdout+c.stderr);
  for(const n of ['Nikki.dll','CoreExtensions.dll','LZCompressLib.dll'])fs.copyFileSync(path.join(lib,n),path.join(util,n));
  fs.writeFileSync(path.join(util,'MustangMeshIsolation.runtimeconfig.json'),'{"runtimeOptions":{"tfm":"netcoreapp3.1","framework":{"name":"Microsoft.NETCore.App","version":"3.1.0"}}}');
  return {dot,dll};
}
const exe=fs.readFileSync(path.join(game,'Speed.exe'));
const global=fs.readFileSync(path.join(game,'Global/GlobalB.lzc'));
const geo=fs.readFileSync(path.join(game,'CARS/MUSTANG/GEOMETRY.BIN'));
const tex=fs.readFileSync(path.join(game,'CARS/MUSTANG/TEXTURES.BIN'));
const sentra=fs.readFileSync(path.join(game,'CARS/SENTRA/GEOMETRY.BIN'));
for(const [k,b] of Object.entries({exe,global,geometry:geo,texture:tex,sentraGeometry:sentra}))need(sha(b)===old[k],k+' checksum mismatch');
const {dot,dll}=compileDbTool();
const refsFile=path.join(util,'CurrentMustangRefs.txt');
const exportResult=cp.spawnSync(dot,[dll,'Export',path.join(game,'Global/GlobalB.lzc'),refsFile],{encoding:'utf8',timeout:120000});
need(exportResult.status===0,'DB export: '+exportResult.stdout+exportResult.stderr);
const refs=fs.readFileSync(refsFile,'utf8').trim().split(/\r?\n/).map(x=>parseInt(x,16));
need(refs.length===374 && new Set(refs).size===374,'Mustang DB reference count');
const source=entries(sentra),current=entries(geo);
need(source.arr.length===398 && current.arr.length===90,'geometry mesh counts');
const sentraByKey=new Map(source.arr.map(x=>[x.key,x]));
const sourceNames=new Map(source.arr.map(x=>[x.key,x.name]));
for(const x of source.arr)if(/_[ABCD]$/.test(x.name))for(const l of 'ABCD'){
  const name=x.name.slice(0,-1)+l,key=binHash(name);
  if(!sourceNames.has(key))sourceNames.set(key,name);
}
const originalKeys=new Set(current.arr.map(x=>x.key));
need(current.arr.every(x=>sentraByKey.has(x.key) && x.name.startsWith('SENTRA_') && binHash(x.name)===x.key),'Mustang mesh names');
const map=new Map();
for(const key of refs){
  const name=sourceNames.get(key)||'';
  const resolved=name && binHash(name)===key;
  const newName=resolved?name.replace(/^SENTRA_/,'MST_'):'MST_KEY_'+hex(key);
  const newKey=binHash(newName);
  need(newName.length<28 && newKey!==key,'new mesh alias');
  map.set(key,{old:key,oldName:name,newName,newKey,source:sentraByKey.has(key)?'SENTRA':'MISSING',local:originalKeys.has(key)});
}
need(map.size===374 && new Set([...map.values()].map(x=>x.newKey)).size===374,'unique Mustang mesh keys');
const otherCars=new Set();for(const d of fs.readdirSync(path.join(game,'CARS'),{withFileTypes:true}).filter(x=>x.isDirectory())){
  const p=path.join(game,'CARS',d.name,'GEOMETRY.BIN');if(!fs.existsSync(p))continue;
  try { for(const x of entries(fs.readFileSync(p)).arr)otherCars.add(x.key); } catch {}
}
need([...map.values()].every(x=>!otherCars.has(x.newKey)),'new mesh key overlaps a stock car');
const proposed=Buffer.from(geo);
const record=current.arr.map(x=>{
  const info=map.get(x.key);need(!!info,'missing mapped mesh');
  need(word(proposed,x.head+8+16)===x.key,'mesh header key');
  proposed.writeUInt32LE(info.newKey,x.head+8+16);
  proposed.fill(0,x.head+8+148,x.head+8+176);
  Buffer.from(info.newName,'ascii').copy(proposed,x.head+8+148);
  return {...x,newKey:info.newKey};
}).sort((a,b)=>a.newKey-b.newKey);
for(let i=0;i<record.length;i++){
  const x=record[i],hp=current.hs.p+8+8*i,op=current.os.p+8+20*i;
  proposed.writeUInt32LE(x.newKey,hp);proposed.writeUInt32LE(x.flag,hp+4);
  proposed.writeUInt32LE(x.newKey,op);proposed.writeUInt32LE(x.offset,op+4);proposed.writeUInt32LE(x.length,op+8);x.tail.copy(proposed,op+12);
}
const verified=entries(proposed);
need(verified.arr.length===90 && verified.arr.every(x=>binHash(x.name)===x.key && !originalKeys.has(x.key)),'output geometry validation');
for(const x of verified.arr){
  const o=record.find(v=>v.newKey===x.key);
  need(o && x.offset===o.offset && x.length===o.length,'mesh position changed');
  const a=Buffer.from(geo.subarray(o.offset,o.offset+o.length)),c=Buffer.from(proposed.subarray(o.offset,o.offset+o.length));
  a.writeUInt32LE(o.newKey,o.head+8+16-o.offset);a.fill(0,o.head+8+148-o.offset,o.head+8+176-o.offset);Buffer.from(map.get(o.key).newName,'ascii').copy(a,o.head+8+148-o.offset);
  need(a.equals(c),'vertex or texture reference changed');
}
need(word(tex,0xB8368)===0x300,'old tire data offset');
const texCandidate=Buffer.from(tex);texCandidate.writeUInt32LE(0xB8580,0xB8368);
need(texCandidate.subarray(0xB8580,0xB8584).toString('ascii')==='JDLZ','tire data stream');
fs.mkdirSync(output,{recursive:true});
const mapFile=path.join(output,'MUSTANG.mesh-key-map.tsv');
fs.writeFileSync(mapFile,[...map.values()].sort((a,b)=>a.old-b.old).map(x=>[hex(x.old),hex(x.newKey),x.oldName,x.newName,x.source,x.local?'LOCAL':'ABSENT'].join('\t')).join('\n')+'\n');
const geoFile=path.join(output,'GEOMETRY.mesh-isolated.BIN'),texFile=path.join(output,'TEXTURES.tire-offset.BIN');
fs.writeFileSync(geoFile,proposed);fs.writeFileSync(texFile,texCandidate);
const oldGlobal=path.join(output,'GlobalB.before-mesh-isolation.lzc'),newGlobal=path.join(output,'GlobalB.mesh-isolated.lzc');
fs.writeFileSync(oldGlobal,global);
const g=Buffer.from(global),start=0x233B9C,stride=0x30,carKey=0x07560F1E;
let fields=0;const touched=new Set();
for(let i=0;i<144;i++){
  const base=start+i*stride;
  need(word(g,base)===carKey,'Mustang row anchor '+i);
  for(const delta of [0x1C,0x20,0x24,0x28]){
    const pos=base+delta,oldKey=word(g,pos);
    if(!oldKey)continue;
    const replacement=map.get(oldKey);
    need(!!replacement,'unmapped Mustang LOD '+hex(oldKey));
    g.writeUInt32LE(replacement.newKey,pos);
    for(let b=0;b<4;b++)touched.add(pos+b);
    fields++;
  }
}
need(fields===426 && g.length===global.length,'Mustang LOD field count/length');
for(let i=0;i<g.length;i++)if(g[i]!==global[i])need(touched.has(i),'change outside Mustang LODs at '+hex(i));
fs.writeFileSync(newGlobal,g);
const newRefs=path.join(util,'CandidateMustangRefs.txt');
const parsed=cp.spawnSync(dot,[dll,'Export',newGlobal,newRefs],{encoding:'utf8',timeout:120000});
need(parsed.status===0,'candidate DB read: '+parsed.stdout+parsed.stderr);
const got=new Set(fs.readFileSync(newRefs,'utf8').trim().split(/\r?\n/).map(x=>parseInt(x,16)));
need(got.size===374 && [...map.values()].every(x=>got.has(x.newKey)),'candidate DB references');
console.log(JSON.stringify({geometryHash:sha(proposed),textureHash:sha(texCandidate),globalHash:sha(g),db:parsed.stdout.trim(),changedLodFields:fields,mapCount:map.size,localMeshes:verified.arr.length,donorAlreadyCopied:63}));
