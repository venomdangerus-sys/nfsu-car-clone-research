import fs from 'node:fs';import crypto from 'node:crypto';
const root='C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research/CarStoreAddonPrototype';
const need=(v,m)=>{if(!v)throw Error(m)};
const source=fs.readFileSync(root+'/AddonPresentationFix.texture-prefetch.cpp','utf8');
const sourceKeys=new Set(source.match(/mustangTextureKeys\[\] = \{([^}]+)\}/s)[1].match(/0x[0-9A-F]+/g).map(s=>parseInt(s,16)));
const texture=fs.readFileSync(root+'/artifacts/Mustang/TEXTURES.unified-bank.BIN');
const geometry=fs.readFileSync(root+'/artifacts/Mustang/GEOMETRY.unified-bank.BIN');
const w=(b,p)=>b.readUInt32LE(p);
function chunks(b,s,e){let a=[];for(let p=s;p<e;){need(p+8<=e,'header');let n=w(b,p+4);need(p+n+8<=e,'chunk overflow');a.push({p,id:w(b,p),n});p+=n+8}return a}
const t=chunks(texture,0,texture.length).find(x=>x.id===0xB3300000);
const inf=chunks(texture,t.p+8,t.p+8+t.n).find(x=>x.id===0xB3310000);
const sub=chunks(texture,inf.p+8,inf.p+8+inf.n),offsets=sub.find(x=>x.id===0x33310003),hashes=sub.find(x=>x.id===0x33310002);
need(offsets&&hashes,'streaming offsets table required');
const all=new Set();for(let i=0;i<hashes.n/8;i++){let k=w(texture,hashes.p+8+i*8),o=offsets.p+8+i*20;need(w(texture,o)===k,'key mismatch');all.add(k);need(w(texture,o+4)+w(texture,o+8)<=texture.length,'stream out of bounds')}
need(offsets.n===148*20,'stream descriptor count');
const required=new Set();
for(const m of chunks(geometry,8,w(geometry,4)+8).filter(x=>x.id===0x80134010))
for(const c of chunks(geometry,m.p+8,m.p+8+m.n))if(c.id===0x134012)
for(let p=c.p+8;p<c.p+8+c.n;p+=8)if(all.has(w(geometry,p)))required.add(w(geometry,p));
need(required.size===28&&sourceKeys.size===28,'28 required keys');
for(const k of required)need(sourceKeys.has(k),'mesh key not prefetched '+k.toString(16));
need(source.includes('count>120')&&source.includes('count==120'),'capacity guards missing');
const sha=crypto.createHash('sha256').update(texture).digest('hex').toUpperCase();
need(sha==='90A6C79FAD808965AA7882C91E06456A8180F6ABE59316BDA4963D225064000A','streaming bank changed');
console.log('PREFETCH_ASSET_CHECK_OK meshTextureKeys=28 covered=28 streamDescriptors=148 bankSha256='+sha);
