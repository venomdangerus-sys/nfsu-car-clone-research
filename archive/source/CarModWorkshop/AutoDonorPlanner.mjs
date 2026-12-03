import fs from 'node:fs';
import path from 'node:path';
import os from 'node:os';
import crypto from 'node:crypto';
import { spawnSync } from 'node:child_process';

const here = path.dirname(new URL(import.meta.url).pathname.replace(/^\/([A-Za-z]:)/, '$1'));
const research = path.dirname(here);
const arg = key => { const i = process.argv.indexOf(key); return i >= 0 ? process.argv[i + 1] : null; };
const game = arg('--game');
const input = arg('--archive');
const output = arg('--output');
const requestedName = arg('--name');
if (!game || !input || !output) throw new Error('Usage: node AutoDonorPlanner.mjs --game GAME --archive RAR_OR_FOLDER --output REPORT.json [--name NEWCAR]');
const sha256 = file => crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex').toUpperCase();
const run = (exe,args) => { const r=spawnSync(exe,args,{encoding:'utf8',timeout:120000,maxBuffer:8*1024*1024}); if(r.error||r.status!==0) throw new Error(String(r.error?.message||r.stderr||r.stdout)); return r.stdout; };
const unrar = ['C:/Program Files/WinRAR/UnRAR.exe','C:/Program Files (x86)/WinRAR/UnRAR.exe'].find(fs.existsSync);
const sourceNames = [];
let stage = null;
let geom, tex;
try {
  if (fs.statSync(input).isDirectory()) {
    const walk = d => fs.readdirSync(d,{withFileTypes:true}).flatMap(x=>x.isDirectory()?walk(path.join(d,x.name)):[path.join(d,x.name)]);
    const all=walk(input);
    sourceNames.push(...all.map(x=>path.relative(input,x).replaceAll('\\','/')));
    const g=all.filter(x=>path.basename(x).toUpperCase()==='GEOMETRY.BIN');
    const t=all.filter(x=>path.basename(x).toUpperCase()==='TEXTURES.BIN');
    if(g.length!==1||t.length!==1||path.dirname(g[0])!==path.dirname(t[0])) throw new Error('Expected exactly one GEOMETRY.BIN/TEXTURES.BIN pair in one directory');
    geom=g[0];tex=t[0];
  } else if (path.extname(input).toLowerCase()==='.rar') {
    if(!unrar) throw new Error('UnRAR.exe not found');
    sourceNames.push(...run(unrar,['lb',input]).split(/\r?\n/).filter(Boolean).map(x=>x.replaceAll('\\','/')));
    const g=sourceNames.filter(x=>path.posix.basename(x).toUpperCase()==='GEOMETRY.BIN');
    const t=sourceNames.filter(x=>path.posix.basename(x).toUpperCase()==='TEXTURES.BIN');
    if(g.length!==1||t.length!==1||path.posix.dirname(g[0])!==path.posix.dirname(t[0])) throw new Error('Expected exactly one GEOMETRY.BIN/TEXTURES.BIN pair in one directory');
    stage=fs.mkdtempSync(path.join(os.tmpdir(),'nfsu-clone-plan-'));
    run(unrar,['e','-y','-inul',input,g[0].replaceAll('/','\\'),stage+'\\']);
    run(unrar,['e','-y','-inul',input,t[0].replaceAll('/','\\'),stage+'\\']);
    geom=path.join(stage,'GEOMETRY.BIN');tex=path.join(stage,'TEXTURES.BIN');
  } else throw new Error('Only RAR or extracted folder is supported');
  if(fs.statSync(geom).size>536870912||fs.statSync(tex).size>536870912) throw new Error('BIN exceeds 512 MiB limit');
  const b=fs.readFileSync(geom);
  const chunks=(first,end)=>{let out=[];for(let i=first;i<end;){if(end-i<8)throw new Error('Truncated GEOMETRY chunk');let n=b.readUInt32LE(i+4);if(n>end-i-8)throw new Error('Invalid GEOMETRY chunk length');out.push({id:b.readUInt32LE(i),offset:i,size:n});i+=8+n;}return out;};
  if(b.readUInt32LE(0)!==0x80134000) throw new Error('Unknown GEOMETRY signature');
  const tab=chunks(8,8+b.readUInt32LE(4)).filter(x=>x.id===0x80134001);
  if(tab.length!==1) throw new Error('Missing GEOMETRY table');
  const inner=chunks(tab[0].offset+8,tab[0].offset+8+tab[0].size);
  const header=inner.find(x=>x.id===0x00134002),hashes=inner.find(x=>x.id===0x00134003);
  if(!header||!hashes)throw new Error('Missing GEOMETRY hash table');
  const meshCount=b.readUInt32LE(header.offset+20);
  if(meshCount>100000||hashes.size!==meshCount*8)throw new Error('Invalid GEOMETRY hash count');
  const mesh=new Set();
  for(let i=0;i<meshCount;i++)mesh.add(b.readUInt32LE(hashes.offset+8+i*8).toString(16).toUpperCase().padStart(8,'0'));

  const global=path.join(game,'Global','GlobalB.lzc');
  const exe=path.join(game,'Speed.exe');
  const backend=path.join(here,'bin','AuditBackend.dll');
  const dotnet=path.join(research,'dotnet-x86','dotnet.exe');
  for(const f of [global,exe,backend,dotnet])if(!fs.existsSync(f))throw new Error('Missing required file: '+f);
  const backendJson=path.join(stage||fs.mkdtempSync(path.join(os.tmpdir(),'nfsu-clone-plan-')),'catalog.json');
  if(!stage)stage=path.dirname(backendJson);
  run(dotnet,[backend,global,tex,'PROPOSED','SENTRA',backendJson]);
  const db=JSON.parse(fs.readFileSync(backendJson,'utf8'));
  if(!Array.isArray(db.allParts))throw new Error('AuditBackend lacks allParts; rebuild it');
  const carMap=new Map(db.cars.map(x=>[x.name.toUpperCase(),x]));
  const candidates=db.allParts.map(x=>{
    const car=carMap.get(x.owner.toUpperCase());
    if(!car||!fs.existsSync(path.join(game,'Cars',x.owner)))return null;
    const refs=new Set(x.parts.flatMap(p=>[p.lodA,p.lodB,p.lodC,p.lodD])
      .filter(Boolean).map(v=>String(v).replace(/^0x/i,'').toUpperCase().padStart(8,'0')).filter(v=>v!=='00000000'));
    const hits=[...mesh].filter(k=>refs.has(k)).length;
    return {donor:x.owner,index:car.index,lodFingerprint:crypto.createHash('sha256').update([...refs].sort().join(',')).digest('hex').slice(0,16),meshMatches:hits,candidateMeshes:mesh.size,donorLodKeys:refs.size,matchRatio:mesh.size?hits/mesh.size:0,partCount:x.partCount};
  }).filter(Boolean).sort((a,b)=>b.meshMatches-a.meshMatches||b.matchRatio-a.matchRatio||a.index-b.index);
  const catalogName=sourceNames.find(x=>/CarTypeInfos\/[^/]+\.bin$/i.test(x));
  const presetName=sourceNames.find(x=>/\.u1car$/i.test(x));
  const carsPath=sourceNames.find(x=>/\bCARS\/[^/]+\/GEOMETRY\.BIN$/i.test(x));
  const identity=catalogName?path.posix.basename(catalogName,'.bin'):presetName?path.posix.basename(presetName,'.u1car'):carsPath?carsPath.split('/').at(-2):path.basename(input,path.extname(input));
  const proposed=(requestedName||identity).toUpperCase().replace(/[^A-Z0-9_]/g,'_').slice(0,32);
  const distinct=candidates.filter((x,i,a)=>a.findIndex(y=>y.lodFingerprint===x.lodFingerprint)===i);
  const top=distinct[0],second=distinct[1];
  const inferred=top&&top.meshMatches>=3&&top.matchRatio>=0.2&&(!second||top.meshMatches>second.meshMatches)?top.donor:null;
  const report={schema:'CarModWorkshop.AutoDonorPlan.v1',game,archive:input,proposedName:proposed,identitySource:catalogName?'CarTypeInfos':presetName?'u1car':carsPath?'CARS path':'archive name',gameSha256:sha256(exe),globalBSha256:sha256(global),geometrySha256:sha256(geom),texturesSha256:sha256(tex),meshEntries:meshCount,uniqueMeshKeys:mesh.size,package:{hasU1car:sourceNames.some(x=>/\.u1car$/i.test(x)),hasCarTypeInfo:sourceNames.some(x=>/CarTypeInfos[/\\]/i.test(x)),hasDBModelParts:sourceNames.some(x=>/DBModelParts[/\\]/i.test(x)),hasEndScript:sourceNames.some(x=>/\.end$/i.test(x)),executablesIgnored:sourceNames.filter(x=>/\.(exe|dll|asi)$/i.test(x)).length},donor:inferred,ranking:distinct.slice(0,12),state:carMap.has(proposed)?'NAME_COLLISION':sourceNames.some(x=>/CarTypeInfos[/\\]/i.test(x))&&sourceNames.some(x=>/DBModelParts[/\\]/i.test(x))?'PACKAGE_CATALOG_UNVALIDATED':inferred?'DONOR_INFERRED':'DONOR_UNRESOLVED',installPerformed:false};
  fs.mkdirSync(path.dirname(output),{recursive:true});
  fs.writeFileSync(output,JSON.stringify(report,null,2)+'\n');
  console.log(JSON.stringify({archive:path.basename(input),name:proposed,state:report.state,donor:inferred,top:report.ranking.slice(0,3),output}));
} finally { if(stage)fs.rmSync(stage,{recursive:true,force:true}); }
