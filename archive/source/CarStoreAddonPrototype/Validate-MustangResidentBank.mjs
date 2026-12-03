import fs from 'node:fs';import crypto from 'node:crypto';
const p='C:/Users/PUBLIC_USER/Documents/Codex/_nfs_research/CarStoreAddonPrototype/artifacts/Mustang/TEXTURES.resident-bank.BIN';
const b=fs.readFileSync(p),word=p=>b.readUInt32LE(p),need=(v,m)=>{if(!v)throw Error(m)};
function chunks(s,e){const a=[];for(let p=s;p<e;){need(p+8<=e,'truncated chunk');const id=word(p),n=word(p+4);need(p+8+n<=e,'chunk overflow');a.push({p,id,n});p+=8+n}return a}
const t=chunks(0,b.length).filter(x=>x.id===0xB3300000);need(t.length===1,'single bank required');
const c=chunks(t[0].p+8,t[0].p+8+t[0].n),info=c.find(x=>x.id===0xB3310000),data=c.find(x=>x.id===0xB3320000);
need(info&&data,'info/data missing');const ic=chunks(info.p+8,info.p+8+info.n),dc=chunks(data.p+8,data.p+8+data.n);
const header=ic.find(x=>x.id===0x33310001),meta=ic.find(x=>x.id===0x33310004),keys=ic.find(x=>x.id===0x33310002),dh=dc.find(x=>x.id===0x33320001),pixels=dc.find(x=>x.id===0x33320002);
need(word(header.p+104)===word(dh.p+20),'bank hash mismatch');
const filePixelStart=(pixels.p+0x87)&~0x7F,pixelLength=pixels.n+8-(filePixelStart-pixels.p);
const n=meta.n/124;need(n===148&&keys.n===n*8,'texture count');
let previous=0;for(let i=0;i<n;i++){const m=meta.p+8+124*i,key=word(m+36),off=word(m+48),size=word(m+56),poff=word(m+52),psz=word(m+60);
need(key>previous&&word(keys.p+8+i*8)===key,'texture key order');previous=key;
need(off!==0xFFFFFFFF&&size>0&&off+size<=pixelLength,'invalid pixel range '+key.toString(16));
need(!psz||poff+psz<=pixelLength,'invalid palette range');
const fmt=ic.find(x=>x.id===0x33310005);need(fmt.n===n*32,'format count');
}
const sha=crypto.createHash('sha256').update(b).digest('hex').toUpperCase();
need(sha==='B3F3F460EC660F74420EB4A759AEF06F988C3E0FE658642CDEE1B516A72B2A32','output hash changed');
console.log('GAME_LOADER_RANGES_OK textures='+n+' bankKey='+word(header.p+104).toString(16).toUpperCase()+' pixelBytes='+pixelLength+' sha256='+sha);
