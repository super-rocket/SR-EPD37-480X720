"""Write a self-contained, offline pixel inspector for epd37_render output."""
from pathlib import Path
import base64
import json
import re
import sys

def encoded(path, size):
    data = path.read_bytes()
    if len(data) != size:
        raise ValueError(f"{path.name} has {len(data)} bytes, expected {size}")
    return base64.b64encode(data).decode("ascii")

folder = Path(sys.argv[1]) if len(sys.argv) == 2 else Path.cwd()
styles = {}
for path in sorted(folder.glob("*.row.bin")):
    if re.fullmatch(r"[0-9]{2}-[a-zA-Z]+\.row\.bin", path.name):
        styles[path.name[:-8]] = encoded(path, 172800)
if not styles:
    raise SystemExit("No *.row.bin output found. Run epd37_render first.")

page = """<!doctype html>
<html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>六色像素查看器 · JD7601</title>
<style>
*{box-sizing:border-box}body{margin:0;color:#1d2b35;background:#f0f3f4;font:15px/1.55 system-ui,sans-serif}
main{max-width:1072px;margin:auto;padding:22px}header,nav{display:flex;align-items:center;gap:12px;flex-wrap:wrap}
header{justify-content:space-between}h1{font-size:24px;margin:4px 0}p{margin:6px 0 18px;color:#52616c}
nav{margin-bottom:18px}button,select{font:inherit;padding:7px 12px;color:inherit;border:1px solid #becad0;background:white;border-radius:8px}
button{cursor:pointer}button[aria-pressed=true]{background:#183e40;color:white}select{min-width:150px}
section{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:18px}
figure{margin:0;border:1px solid #d3dce0;border-radius:12px;background:white;padding:11px}
figcaption{display:flex;justify-content:space-between;gap:6px;margin-bottom:10px;font-weight:600;flex-wrap:wrap}
div{overflow:auto}canvas{width:100%;max-width:480px;display:block;margin:auto;image-rendering:pixelated}
.zoom canvas{width:960px;max-width:none} .zoom div{max-height:72vh}
small{letter-spacing:.08em;color:#285b5d;font-weight:650}
@media(max-width:650px){section{grid-template-columns:1fr}main{padding:14px}}
</style>
<main><header><h1>六色像素查看器</h1><small>EPD037A02 · 480 × 720</small></header>
<p>左右对比两种算法输出。颜色按六种标准色显示，实物效果还受墨水和环境光影响。</p>
<nav><button id="zoom" aria-pressed="false">放大像素</button><span>每帧 172,800 字节 · 4 bpp</span></nav>
<section></section></main>
<script>
const packed=__PACKED__;
const names=Object.keys(packed);
const inks=[0x000000,0xffffff,0xffff00,0xff0000,null,0x0000ff,0x00ff00];
function draw(canvas,name) {
 const ctx=canvas.getContext("2d"), image=ctx.createImageData(480,720), bytes=atob(packed[name]);
 for(let i=0;i<480*720;i++){
   const code=(bytes.charCodeAt(i>>1) >> ((i&1)?0:4)) & 15, c=inks[code], j=i*4;
   if(c==null) throw new Error(name+" invalid pigment at "+i);
   image.data[j]=c>>16; image.data[j+1]=(c>>8)&255; image.data[j+2]=c&255; image.data[j+3]=255;
 }
 ctx.putImageData(image,0,0);
}
for(const side of [0,1]){
 const figure=document.createElement("figure");
 figure.innerHTML='<figcaption></figcaption><div><canvas width="480" height="720"></canvas></div>';
 const label=figure.querySelector("figcaption"), pick=document.createElement("select"), canvas=figure.querySelector("canvas");
 label.textContent=side?"对比 B":"对比 A";
 pick.setAttribute("aria-label", label.textContent);
 for(const name of names) pick.add(new Option(name.replace("-", " · "),name));
 pick.value=names[side?Math.min(6,names.length-1):0];
 pick.onchange=()=>draw(canvas,pick.value);
 label.appendChild(pick);
 document.querySelector("section").appendChild(figure);
 pick.onchange();
}
const zoom=document.getElementById("zoom");
zoom.onclick=()=>{
 const active=document.body.classList.toggle("zoom");
 zoom.setAttribute("aria-pressed",String(active));
 zoom.textContent=active?"适应窗口":"放大像素";
};
</script></html>
"""
dest = folder / "viewer.html"
dest.write_text(page.replace("__PACKED__", json.dumps(styles)), encoding="utf-8")
print(dest)
