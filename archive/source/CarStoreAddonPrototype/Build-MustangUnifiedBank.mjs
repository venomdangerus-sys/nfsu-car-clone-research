import fs from 'node:fs';
import path from 'node:path';
import crypto from 'node:crypto';
const root='C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research/CarStoreAddonPrototype';
const game='C:/Games/NFSU Graphics Menu Test';
const out=path.join(root,'artifacts/Mustang');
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

const tex=fs.readFileSync(path.join(game,'CARS/MUSTANG/TEXTURES.BIN'));
const geo=fs.readFileSync(path.join(game,'CARS/MUSTANG/GEOMETRY.BIN'));
need(H(tex)==='A11AFCC878E3505B7F4EFEB2D099FECF690996577C60AE3F6EBB6AB003ACCE00','unexpected texture input');
need(H(geo)==='76A55F411E64BD34C68FCBE63AB660B7A0E30BF053CC6976F113AAF3A81C5085','unexpected geometry input');
function chunk(id,payload){const h=Buffer.alloc(8);h.writeUInt32LE(id);h.writeUInt32LE(payload.length,4);return Buffer.concat([h,payload])}
function pad(pos,align){let n=(align-pos%align)%align;if(n<8)n+=align;return chunk(0,Buffer.alloc(n-8))}
function decode(b){
 const all=[];
 for(const bank of chunks(b,0,b.length).filter(c=>c.id===0xB3300000)){
  const c=chunks(b,bank.p+8,bank.p+8+bank.size),info=c.find(c=>c.id===0xB3310000);
  need(info,'TPK info missing');
  const ss=chunks(b,info.p+8,info.p+8+info.size),pick=id=>ss.find(s=>s.id===id);
  const hash=pick(0x33310002),offs=pick(0x33310003),meta=pick(0x33310004),fmt=pick(0x33310005);
  const n=hash.size/8;need(meta.size===n*124&&offs.size===n*20&&fmt.size===n*32,'TPK counts');
  for(let i=0;i<n;i++){
   const key=word(b,hash.p+8+i*8),op=offs.p+8+i*20,mp=meta.p+8+i*124,start=word(b,op+4),len=word(b,op+8);
   need(key===word(b,op)&&key===word(b,mp+36),'source texture keys disagree');
   need(start>=bank.p&&start+len<=bank.p+8+bank.size,'source pixels outside bank');
   all.push({old:key,bank:bank.p,name:b.subarray(mp+12,mp+36).toString('ascii').split('\0')[0],
    hashTail:Buffer.from(b.subarray(hash.p+12+i*8,hash.p+16+i*8)),
    offTail:Buffer.from(b.subarray(op+12,op+20)),meta:Buffer.from(b.subarray(mp,mp+124)),
    fmt:Buffer.from(b.subarray(fmt.p+8+i*32,fmt.p+8+(i+1)*32)),data:Buffer.from(b.subarray(start,start+len))});
  }
 }
 return all;
}
const entries=decode(tex);need(entries.length===148,'source texture count');
need(new Set(entries.map(e=>e.old)).size===148,'source texture key collision');
const blocked=new Set(entries.map(e=>e.old));
const cars=path.join(game,'CARS'),others=[];
for(const d of fs.readdirSync(cars,{withFileTypes:true}).filter(d=>d.isDirectory()&&d.name!=='MUSTANG')){
 const p=path.join(cars,d.name,'TEXTURES.BIN');if(fs.existsSync(p))others.push(fs.readFileSync(p));
}
let seed=0x4D535455;const used=new Set(),map=new Map();
for(const e of entries){
 let key,name;
 do {seed^=seed<<13;seed^=seed>>>17;seed^=seed<<5;seed>>>=0;name='MSTU_'+hx(seed);key=hname(name);
 let q=Buffer.alloc(4);q.writeUInt32LE(key);
 if(!blocked.has(key)&&!used.has(key)&&!others.some(b=>b.indexOf(q)>=0))break;
 }while(true);
 e.key=key;e.alias=name;used.add(key);map.set(e.old,key);
 e.meta.fill(0,0,12);e.meta.fill(0,12,36);Buffer.from(name).copy(e.meta,12);e.meta.writeUInt32LE(key,36);
 // Reset runtime links and state exactly as in stock texture records.
 // Preserve all on-disk format/flags bytes outside the name and key.
}
entries.sort((a,b)=>a.key-b.key);
const name='MUSTANG_UNIFIED',resource='Global\\Art\\Cars\\MUSTANG\\MUSTANG_Textures.tpk',bankKey=hname(resource);
const header=Buffer.alloc(124);header.writeUInt32LE(4);Buffer.from(name).copy(header,4);Buffer.from(resource).copy(header,32);header.writeUInt32LE(bankKey,96);
const hashes=Buffer.alloc(entries.length*8),offsets=Buffer.alloc(entries.length*20);
entries.forEach((e,i)=>{hashes.writeUInt32LE(e.key,8*i);e.hashTail.copy(hashes,8*i+4);offsets.writeUInt32LE(e.key,20*i);offsets.writeUInt32LE(e.data.length,20*i+8);e.offTail.copy(offsets,20*i+12)});
let infoPayload=Buffer.concat([chunk(0x33310001,header),chunk(0x33310002,hashes),chunk(0x33310003,offsets),
 chunk(0x33310004,Buffer.concat(entries.map(e=>e.meta))),chunk(0x33310005,Buffer.concat(entries.map(e=>e.fmt)))]);
const prefixPad=pad(8,64);const infoStart=8+prefixPad.length;const info=chunk(0xB3310000,infoPayload);
const dataStart=infoStart+info.length+pad(infoStart+info.length,128).length;
const dh=Buffer.alloc(24);dh.writeUInt32LE(1,8);dh.writeUInt32LE(bankKey,12);
const dp=pad(dataStart+8+8+dh.length,128);
const pixelPrefix=Buffer.alloc(120);
const pixelStart=dataStart+8+8+dh.length+dp.length+8+pixelPrefix.length;
let cursor=pixelStart;
entries.forEach((e,i)=>{offsets.writeUInt32LE(cursor,20*i+4);cursor+=e.data.length});
// Regenerate info with final absolute offsets.
infoPayload=Buffer.concat([chunk(0x33310001,header),chunk(0x33310002,hashes),chunk(0x33310003,offsets),
 chunk(0x33310004,Buffer.concat(entries.map(e=>e.meta))),chunk(0x33310005,Buffer.concat(entries.map(e=>e.fmt)))]);
const data=chunk(0xB3320000,Buffer.concat([chunk(0x33320001,dh),dp,chunk(0x33320002,Buffer.concat([pixelPrefix,...entries.map(e=>e.data)]))]));
const newTex=chunk(0xB3300000,Buffer.concat([prefixPad,chunk(0xB3310000,infoPayload),pad(infoStart+info.length,128),data]));
const parsed=parseGeo(geo),stats={n:0};
for(const e of parsed.entries)patchRefs(e.data,map,stats);
const newGeo=packGeo(parsed,parsed.entries);
const reread=decode(newTex);
need(reread.length===148,'roundtrip textures');
for(let i=0;i<148;i++){need(reread[i].old===entries[i].key&&reread[i].data.equals(entries[i].data),'pixels changed');need(hname(reread[i].name)===reread[i].old,'name/hash mismatch')}
const checked=parseGeo(newGeo);
let references=0;
for(const e of checked.entries)for(const c of chunks(e.data,8,e.data.length))if(c.id===0x134012)for(let p=c.p+8;p<c.p+8+c.size;p+=8){const key=word(e.data,p);need(!map.has(key),'old texture reference survived');if(used.has(key))references++}
need(references===stats.n,'reference roundtrip');
fs.writeFileSync(path.join(out,'TEXTURES.unified-bank.BIN'),newTex);
fs.writeFileSync(path.join(out,'GEOMETRY.unified-bank.BIN'),newGeo);
fs.writeFileSync(path.join(out,'MUSTANG.unified-textures.tsv'),['oldKey\toldName\tsourceBank\tprivateKey\tprivateName\tpixelBytes',
 ...entries.map(e=>[hx(e.old),e.name,hx(e.bank),hx(e.key),e.alias,e.data.length].join('\t'))].join('\n')+'\n');
console.log(JSON.stringify({textureHash:H(newTex),geometryHash:H(newGeo),textureBytes:newTex.length,geometryBytes:newGeo.length,bankKey:hx(bankKey),textures:entries.length,meshes:parsed.entries.length,changedRefs:stats.n,pixelStart:hx(pixelStart),bodyMeshKeysUnchanged:true},null,2));
