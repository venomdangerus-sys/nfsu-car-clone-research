import {readFile,writeFile} from 'node:fs/promises';
import {inflateSync} from 'node:zlib';
import {resolve} from 'node:path';
const [input,output]=process.argv.slice(2);
if(!input||!output||resolve(input)===resolve(output))throw Error('Expected distinct input PNG and output DDS');
const png=await readFile(input);
if(png.subarray(0,8).toString('hex')!=='89504e470d0a1a0a'||png[24]!==8||png[25]!==6||png[28]!==0)throw Error('Expected noninterlaced RGBA8 PNG');
const width=png.readUInt32BE(16),height=png.readUInt32BE(20);
if(width*height>16000000)throw Error('Image too large');
const blocks=[];
for(let at=8;at+12<=png.length;){const size=png.readUInt32BE(at),type=png.toString('ascii',at+4,at+8);if(at+12+size>png.length)throw Error('Truncated PNG');if(type==='IDAT')blocks.push(png.subarray(at+8,at+8+size));at+=size+12;if(type==='IEND')break;}
const stride=width*4,scan=inflateSync(Buffer.concat(blocks)),rgba=Buffer.alloc(stride*height);
if(scan.length!==(stride+1)*height)throw Error('Invalid scanline size');
const paeth=(a,b,c)=>{const p=a+b-c,da=Math.abs(p-a),db=Math.abs(p-b),dc=Math.abs(p-c);return da<=db&&da<=dc?a:db<=dc?b:c;};
for(let y=0;y<height;y++){const f=scan[y*(stride+1)];if(f>4)throw Error('Bad PNG filter');for(let x=0;x<stride;x++){const left=x>=4?rgba[y*stride+x-4]:0,up=y?rgba[(y-1)*stride+x]:0,corner=y&&x>=4?rgba[(y-1)*stride+x-4]:0;rgba[y*stride+x]=(scan[y*(stride+1)+1+x]+(f===1?left:f===2?up:f===3?Math.floor((left+up)/2):f===4?paeth(left,up,corner):0))&255;}}
let x0=width,y0=height,x1=-1,y1=-1;
for(let y=0;y<height;y++)for(let x=0;x<width;x++)if(rgba[(y*width+x)*4+3]>1){x0=Math.min(x0,x);x1=Math.max(x1,x);y0=Math.min(y0,y);y1=Math.max(y1,y);}
if(x1<x0)throw Error('Empty alpha channel');
const tw=256,th=64,bw=x1-x0+1,bh=y1-y0+1,scale=Math.min(tw/bw,th/bh),dw=Math.round(bw*scale),dh=Math.round(bh*scale),left=Math.floor((tw-dw)/2),top=Math.floor((th-dh)/2);
const pixels=Buffer.alloc(tw*th*4);
for(let y=0;y<dh;y++)for(let x=0;x<dw;x++){
 const sx=Math.max(x0,Math.min(x1,x0+(x+.5)/scale-.5)),sy=Math.max(y0,Math.min(y1,y0+(y+.5)/scale-.5)),ix=Math.floor(sx),iy=Math.floor(sy),fx=sx-ix,fy=sy-iy;
 const weights=[(1-fx)*(1-fy),fx*(1-fy),(1-fx)*fy,fx*fy],positions=[iy*width+ix,iy*width+Math.min(x1,ix+1),Math.min(y1,iy+1)*width+ix,Math.min(y1,iy+1)*width+Math.min(x1,ix+1)];
 let alpha=0;const rgb=[0,0,0];for(let j=0;j<4;j++){const p=positions[j]*4,a=rgba[p+3]/255;alpha+=weights[j]*a;for(let c=0;c<3;c++)rgb[c]+=weights[j]*a*rgba[p+c];}
 const p=((y+top)*tw+x+left)*4;if(alpha>0){pixels[p]=Math.round(rgb[2]/alpha);pixels[p+1]=Math.round(rgb[1]/alpha);pixels[p+2]=Math.round(rgb[0]/alpha);pixels[p+3]=Math.round(alpha*255);}
}
const header=Buffer.alloc(128);header.write('DDS ');for(const [at,value]of [[4,124],[8,0x100F],[12,th],[16,tw],[20,tw*4],[28,1],[76,32],[80,0x41],[88,32],[92,0x00FF0000],[96,0x0000FF00],[100,0x000000FF],[104,0xFF000000],[108,0x1000]])header.writeUInt32LE(value,at);
await writeFile(output,Buffer.concat([header,pixels]));
console.log(JSON.stringify({source:[width,height],alphaBounds:[x0,y0,x1,y1],dds:[tw,th],content:[dw,dh],format:'A8R8G8B8'}));
