import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';

const game='C:/Games/NFSU Graphics Menu Test';
const repo='C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research';
const dir=path.join(repo,'CarStoreAddonPrototype');
const out=path.join(dir,'artifacts/Mustang');
const expected={tex:'5397B124120AAE1D8E904669271AFB6C11A43A40821D703F8B5A2FF628F5A23C',geo:'0D3F0E5894710080FB17F427FB54D3829369EEA26593E2B55A3B1842E84341BC',st:'DBB4E38BE76A56DE64F381B4D6299F80A74BECFA388C3896004019325D764090',sg:'8C8995CF28BFE75DAD0F5B00B271ABB6AD506970F6D27DFBE99D20C6FDDF5CD4'};
const H=b=>crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
const word=(b,o)=>b.readUInt32LE(o);
const need=(x,m)=>{if(!x)throw Error(m)};
const hname=s=>{let h=0xFFFFFFFF;for(const c of s)h=(Math.imul(h,33)+c.charCodeAt(0))>>>0;return h>>>0};
function chunks(b,start,end){let r=[];for(let p=start;p<end;){need(p+8<=end,'chunk header truncated');let id=word(b,p),size=word(b,p+4);need(size<=end-p-8,'chunk exceeds container');r.push({id,p,size});p+=8+size}return r}
const hx=n=>(n>>>0).toString(16).toUpperCase().padStart(8,'0');
function parseGeo(b){
 need(word(b,0)===0x80134000&&word(b,4)<=b.length-8,'bad geometry');
 const top=chunks(b,8,word(b,4)+8),tab=top.find(x=>x.id===0x80134001);need(tab,'table missing');
 const subs=chunks(b,tab.p+8,tab.p+8+tab.size),hd=subs.find(x=>x.id===0x00134002),hs=subs.find(x=>x.id===0x00134003),os=subs.find(x=>x.id===0x00134004);
 need(hd&&hs&&os,'table parts missing');const n=word(b,hd.p+20);
 need(hs.size===n*8&&os.size===n*20,'bad geometry count');let es=[];
 for(let i=0;i<n;i++){const hp=hs.p+8+i*8,op=os.p+8+i*20,k=word(b,hp),mp=word(b,op+4),len=word(b,op+8),m=top.find(x=>x.p===mp);need(m&&m.size+8===len&&word(b,op)===k,'bad mesh '+hx(k));es.push({key:k,flags:word(b,hp+4),tail:Buffer.from(b.subarray(op+12,op+20)),data:Buffer.from(b.subarray(mp,mp+len))})}
 need(es.every((e,i)=>!i||es[i-1].key<e.key),'geometry key order');return{header:Buffer.from(b.subarray(hd.p+8,hd.p+8+hd.size)),entries:es}
}
function meshHeader(data){const h=chunks(data,8,data.length).find(x=>x.id===0x00134011);need(h&&h.size===176,'mesh header');return h}
function patchRefs(data,map,stats){for(const c of chunks(data,8,data.length)){if(c.id!==0x00134012)continue;need(c.size%8===0,'texture refs malformed');for(let p=c.p+8;p<c.p+8+c.size;p+=8){let old=word(data,p);if(map.has(old)){data.writeUInt32LE(map.get(old),p);stats.n++;}}}}
function packGeo(parsed,entries){
 entries.sort((a,b)=>a.key-b.key);const hd=Buffer.from(parsed.header);hd.writeUInt32LE(entries.length,12);
 const chunk=(id,b)=>{let h=Buffer.alloc(8);h.writeUInt32LE(id);h.writeUInt32LE(b.length,4);return Buffer.concat([h,b])};
 const hash=Buffer.alloc(entries.length*8),offs=Buffer.alloc(entries.length*20);
 entries.forEach((e,i)=>{hash.writeUInt32LE(e.key,i*8);hash.writeUInt32LE(e.flags,i*8+4)});
 const tablePayload=Buffer.concat([chunk(0x00134002,hd),chunk(0x00134003,hash),chunk(0x00134004,offs),chunk(0x80134008,Buffer.alloc(0))]);
 const tableChunk=chunk(0x80134001,tablePayload),parts=[Buffer.alloc(16),tableChunk];let pos=16+tableChunk.length,meshPos=[];
 for(const e of entries){let gap=(128-pos%128)%128;if(gap<8)gap+=128;let pad=Buffer.alloc(gap);pad.writeUInt32LE(0);pad.writeUInt32LE(gap-8,4);parts.push(pad);pos+=gap;need(pos%128===0,'mesh alignment');meshPos.push(pos);parts.push(e.data);pos+=e.data.length}
 const out=Buffer.concat(parts,pos);out.writeUInt32LE(0x80134000,0);out.writeUInt32LE(out.length-8,4);out.writeUInt32LE(0x80134001,16);out.writeUInt32LE(tablePayload.length,20);
 const offStart=16+8+8+hd.length+8+hash.length;need(word(out,offStart)===0x00134004,'offset chunk offset');
 entries.forEach((e,i)=>{let p=offStart+8+i*20;out.writeUInt32LE(e.key,p);out.writeUInt32LE(meshPos[i],p+4);out.writeUInt32LE(e.data.length,p+8);e.tail.copy(out,p+12)});
 const verify=parseGeo(out);need(verify.entries.length===entries.length,'roundtrip mesh count');
 verify.entries.forEach((e,i)=>need(e.key===entries[i].key&&e.data.equals(entries[i].data),'roundtrip mesh '+hx(e.key)));return out
}
const tex=fs.readFileSync(path.join(game,'CARS/MUSTANG/TEXTURES.BIN')),geo=fs.readFileSync(path.join(game,'CARS/MUSTANG/GEOMETRY.BIN')),st=fs.readFileSync(path.join(game,'CARS/SENTRA/TEXTURES.BIN')),sg=fs.readFileSync(path.join(game,'CARS/SENTRA/GEOMETRY.BIN'));
need(H(tex)===expected.tex,'Mustang texture hash changed '+H(tex));need(H(geo)===expected.geo,'Mustang geometry hash changed '+H(geo));need(H(st)===expected.st,'Sentra texture hash changed '+H(st));need(H(sg)===expected.sg,'Sentra geometry hash changed '+H(sg));
need(tex.length===0xBB380&&st.length===0xC6900&&word(st,0)===0xB3300000,'unexpected TPK format');
const inv=fs.readFileSync(path.join(dir,'MUSTANG_MESH_INVENTORY.tsv'),'utf8').trim().split(/\r?\n/).slice(1).map(x=>x.split('\t'));
const local=inv.filter(r=>r[2]==='MUSTANG/GEOMETRY.BIN'&&/^Sentra/.test(r[3]));need(local.length>=65,'donor mesh inventory mismatch');
const donorMeshKeys=new Set(local.map(r=>parseInt(r[5],16)>>>0));
const brake=inv.filter(r=>/^SENTRA_KIT00_BRAKELIGHT_[ABC]$/.test(r[1]));need(brake.length===3,'brakelight inventory mapping missing');
const oldKeys=[];for(let i=0;i<120;i++){const k=word(st,0xA4+8*i);need(word(st,0x46C+20*i)===k&&word(st,0xDF8+124*i)===k,'donor key tables disagree');if(i)need(oldKeys[i-1]<k,'donor keys unsorted');oldKeys.push(k)}
const baseKeys=new Set();for(let i=0;i<27;i++)baseKeys.add(word(tex,0xD4+8*i));baseKeys.add(0x57589AF1);
const blocked=new Set([...baseKeys,...oldKeys]);const cars=path.join(game,'CARS');
const other=[];for(const c of fs.readdirSync(cars,{withFileTypes:true}).filter(x=>x.isDirectory()&&x.name.toUpperCase()!=='MUSTANG')){const p=path.join(cars,c.name,'TEXTURES.BIN');if(fs.existsSync(p))other.push({name:c.name,b:fs.readFileSync(p)})}
function namesFor(seed){
 let state=seed>>>0,pool=new Map();while(pool.size<6000){state^=state<<13;state^=state>>>17;state^=state<<5;state>>>=0;const name='MSTX_'+state.toString(16).toUpperCase().padStart(8,'0'),key=hname(name);if(!blocked.has(key))pool.set(key,name)}
 const sorted=[...pool].sort((a,b)=>a[0]-b[0]);return Array.from({length:120},(_,i)=>sorted[Math.floor((i+.5)*sorted.length/120)])
}
let aliases=[],attempt=0;while(attempt<10){aliases=namesFor((0x4D535458+attempt*0x1F123BB5)>>>0);let collisions=[];for(const [key,name] of aliases){const q=Buffer.alloc(4);q.writeUInt32LE(key);if(tex.indexOf(q)>=0||other.some(x=>x.b.indexOf(q)>=0))collisions.push([key,name])}if(!collisions.length)break;collisions.forEach(x=>blocked.add(x[0]));attempt++}
need(aliases.length===120&&attempt<10,'could not generate collision-free aliases');
const oldToNew=new Map(aliases.map((x,i)=>[oldKeys[i],x[0]]));
const bank=Buffer.from(st),resource='Global\\\\Art\\\\Cars\\\\MUSTANG\\\\MUSTANG_Extras.tpk',rbuf=Buffer.from(resource,'ascii');
need(rbuf.length<64,'resource path too long');bank.fill(0,0x40,0x80);rbuf.copy(bank,0x40);bank.writeUInt32LE(hname(resource),0x80);
for(let i=0;i<120;i++){
 const key=aliases[i][0],name=aliases[i][1],off=0x46C+i*20+4,raw=word(bank,off);need(raw>=0x5800&&raw<st.length,'pixel source offset invalid '+i);
 bank.writeUInt32LE(raw+0xBB400,off);
 for(const p of [0xA4+8*i,0x46C+20*i,0xDF8+124*i])bank.writeUInt32LE(key,p);
 bank.fill(0,0xDE0+i*124,0xDE0+i*124+24);Buffer.from(name,'ascii').copy(bank,0xDE0+i*124);need(hname(name)===key,'alias hash mismatch');
}
const base=Buffer.alloc(0xBB400);tex.copy(base);base.writeUInt32LE(0,0xBB380);base.writeUInt32LE(0x78,0xBB384);
const newTex=Buffer.concat([base,bank]);need(newTex.length===0x181D00,'texture output size '+newTex.length);
need(newTex.subarray(0,tex.length).equals(tex),'original Mustang banks changed');
const parsed=parseGeo(geo),donor=parseGeo(sg),current=new Map(parsed.entries.map(e=>[e.key,e])),src=new Map(donor.entries.map(e=>[e.key,e]));
need(local.every(r=>current.has(parseInt(r[5],16)>>>0)),'inventoried donor mesh missing');
for(const r of brake){const tk=parseInt(r[5],16)>>>0;need(!current.has(tk),'brakelight already in Mustang');donorMeshKeys.add(tk)}
const stats={n:0};for(const k of donorMeshKeys){const e=current.get(k);if(e)patchRefs(e.data,oldToNew,stats)}
const add=[];for(const r of brake){const sourceKey=parseInt(r[0],16)>>>0,targetKey=parseInt(r[5],16)>>>0,name=r[4],s=src.get(sourceKey);need(s,'Sentra source mesh missing '+hx(sourceKey));const e={key:targetKey,flags:s.flags,tail:Buffer.from(s.tail),data:Buffer.from(s.data)};const h=meshHeader(e.data);e.data.writeUInt32LE(targetKey,h.p+24);e.data.fill(0,h.p+156,h.p+184);Buffer.from(name,'ascii').copy(e.data,h.p+156);need(hname(name)===targetKey,'mesh alias hash mismatch '+name);patchRefs(e.data,oldToNew,stats);add.push(e)}
need(stats.n>0,'no donor texture refs patched');
const newGeo=packGeo(parsed,[...parsed.entries,...add]),check=parseGeo(newGeo);
need(check.entries.length===parsed.entries.length+3,'added brakelight LOD count');
for(const r of brake){const k=parseInt(r[5],16)>>>0,e=check.entries.find(x=>x.key===k),h=meshHeader(e.data);need(word(e.data,h.p+24)===k,'brakelight internal key mismatch')}
for(const k of donorMeshKeys){const e=check.entries.find(x=>x.key===k);if(!e)continue;for(const c of chunks(e.data,8,e.data.length))if(c.id===0x00134012)for(let p=c.p+8;p<c.p+8+c.size;p+=8)need(!oldToNew.has(word(e.data,p)),'unpatched donor texture key')}
const aliasLines=['index\tsourceName\tsourceKey\tMustangAlias\tprivateKey'];
for(let i=0;i<120;i++){const sourceName=st.subarray(0xDE0+i*124,0xDE0+i*124+24).toString('ascii').split(String.fromCharCode(0))[0];aliasLines.push([i,sourceName,hx(oldKeys[i]),aliases[i][1],hx(aliases[i][0])].join('\t'))}
fs.mkdirSync(out,{recursive:true});
fs.writeFileSync(path.join(out,'MUSTANG.donor-texture-aliases.tsv'),aliasLines.join('\n')+'\n');
const tout=path.join(out,'TEXTURES.donor-bank-repair.BIN'),gout=path.join(out,'GEOMETRY.donor-bank-repair.BIN');fs.writeFileSync(tout,newTex);fs.writeFileSync(gout,newGeo);
console.log(JSON.stringify({inputs:{mustangTexture:H(tex),mustangGeometry:H(geo),sentraTexture:H(st),sentraGeometry:H(sg)},outputs:{texture:H(newTex),geometry:H(newGeo),textureBytes:newTex.length,geometryBytes:newGeo.length},donorTextures:120,privateAliases:aliases.length,collisionScanCars:other.length,localSentraMeshes:local.length,addedBrakelightLOD:brake.map(r=>r[4]+' '+r[5]),patchedDonorTextureRefs:stats.n,aliasExamples:aliases.slice(0,6).map(x=>({key:hx(x[0]),name:x[1]}))},null,2));