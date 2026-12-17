#!/usr/bin/env python3
"""Builds the DAQ Studio user manual (HTML + PDF) and the subtitled tutorial videos, in Traditional Chinese and English.

Usage: build_manual.py <output-folder>
  Needs Pillow, ffmpeg, node with playwright + chromium (for the PDF).
  Pictures: img/ (Chinese UI) and img_en/ (English UI), both made by the daq_studio_manual_shots tool.
  Result: <output>/<lang>/DAQ_Studio_Manual_<lang>.html  (self-contained: pictures, videos and subtitles embedded)
          <output>/<lang>/DAQ_Studio_Manual_<lang>.pdf
          <output>/<lang>/videos/*.mp4 / .srt / .vtt
The videos are slideshows of the screenshots with burned-in captions."""
import base64, html, importlib, os, shutil, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
OUT = sys.argv[1] if len(sys.argv) > 1 else "manual_out"
FONT = next((p for p in ["/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
                         "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                         "C:/Windows/Fonts/msjhbd.ttc"] if os.path.exists(p)), None)
LANGS = [("zh-TW", "content_zh", "img"), ("en", "content_en", "img_en")]

UI = {
    "zh-TW": dict(search="搜尋手冊…", none="找不到符合的內容", play="▶ 看示範", videos="影片教學", close="關閉", dark="深色", light="淺色",
                  other="English", other_file="DAQ_Studio_Manual_en.html", pdf_video="影片請看 HTML 版手冊", top="回到頂端", video_hint="影片為逐步導覽，附字幕", steps="個步驟"),
    "en": dict(search="Search the manual…", none="Nothing found", play="▶ Watch", videos="Video tutorials", close="Close", dark="Dark", light="Light",
               other="繁體中文", other_file="DAQ_Studio_Manual_zh-TW.html", pdf_video="Watch it in the HTML manual", top="Back to top", video_hint="Step-by-step tours with subtitles", steps="steps"),
}

CSS = """
:root{--bg:#f4f6fb;--card:#fff;--text:#1d2430;--muted:#5a6577;--line:#e1e6f0;--accent:#2f6fed;--accent2:#1fb6a6;--soft:#eaf0ff;--shadow:0 6px 24px #1d243014}
[data-theme=dark]{--bg:#12161d;--card:#1b212c;--text:#e6ebf4;--muted:#9aa6ba;--line:#2a3342;--accent:#6ea0ff;--accent2:#43d1c0;--soft:#222c40;--shadow:0 6px 24px #0008}
*{box-sizing:border-box}html{scroll-behavior:smooth;scroll-padding-top:84px}
body{margin:0;font-family:'Segoe UI','Noto Sans CJK TC','Microsoft JhengHei',sans-serif;background:var(--bg);color:var(--text);line-height:1.75}
header.top{position:sticky;top:0;z-index:20;display:flex;align-items:center;gap:14px;padding:10px 22px;background:var(--card);border-bottom:1px solid var(--line);box-shadow:var(--shadow)}
header.top .brand{display:flex;gap:14px;align-items:center;background:#fff;border-radius:10px;padding:4px 12px}header.top .brand img{height:30px}
header.top h1{font-size:18px;margin:0;flex:1;white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
#q{width:min(320px,34vw);padding:8px 14px;border-radius:999px;border:1px solid var(--line);background:var(--bg);color:var(--text);font-size:14px;outline:none}
#q:focus{border-color:var(--accent);box-shadow:0 0 0 3px var(--soft)}
.btn{border:1px solid var(--line);background:var(--card);color:var(--text);border-radius:999px;padding:6px 14px;font-size:13px;cursor:pointer;text-decoration:none;white-space:nowrap}
.btn:hover{border-color:var(--accent);color:var(--accent)}
.layout{display:flex;gap:28px;max-width:1280px;margin:0 auto;padding:26px 22px 80px}
nav.toc{position:sticky;top:84px;align-self:flex-start;width:260px;flex:none;max-height:calc(100vh - 110px);overflow:auto;padding-right:6px}
nav.toc a{display:block;padding:7px 12px;border-radius:8px;color:var(--muted);text-decoration:none;font-size:14px;border-left:3px solid transparent}
nav.toc a:hover{background:var(--soft);color:var(--text)}nav.toc a.active{background:var(--soft);color:var(--accent);border-left-color:var(--accent);font-weight:600}
nav.toc a.hidden{display:none}
main{flex:1;min-width:0}
.hero{background:linear-gradient(120deg,var(--accent),var(--accent2));color:#fff;border-radius:18px;padding:30px 34px;margin-bottom:26px;box-shadow:var(--shadow)}
.hero h2{margin:0 0 6px;font-size:30px;color:#fff;border:0;padding:0}.hero p{margin:0;opacity:.95}.hero .note{opacity:.85;font-size:13px;margin-top:8px}
section.card{background:var(--card);border:1px solid var(--line);border-radius:16px;padding:22px 28px;margin-bottom:22px;box-shadow:var(--shadow)}
section.card h2{margin:0 0 6px;font-size:24px;color:var(--accent)}section.card .intro{color:var(--muted);margin:0 0 12px}
section.card ul{padding-left:22px}section.card li{margin:5px 0}
figure{margin:16px 0;text-align:center}figure img{max-width:100%;border:1px solid var(--line);border-radius:10px;box-shadow:var(--shadow);cursor:zoom-in;transition:transform .15s}
figure img:hover{transform:scale(1.01)}figcaption{font-size:13px;color:var(--muted);margin-top:6px}
.watch{display:inline-flex;align-items:center;gap:8px;margin:6px 0 2px;padding:8px 16px;border-radius:999px;border:0;background:var(--accent);color:#fff;font-size:14px;cursor:pointer}
.watch:hover{filter:brightness(1.1)}.watch small{opacity:.8}
.vgrid{display:grid;grid-template-columns:repeat(auto-fill,minmax(250px,1fr));gap:14px;margin-top:12px}
.vcard{border:1px solid var(--line);border-radius:12px;background:var(--bg);padding:14px;cursor:pointer}.vcard:hover{border-color:var(--accent)}
.vcard b{display:block;margin-bottom:4px}.vcard span{font-size:13px;color:var(--muted)}
dialog{border:0;border-radius:16px;padding:0;background:#0b0e14;color:#fff;width:min(960px,94vw);box-shadow:0 20px 80px #000a}
dialog::backdrop{background:#000b}dialog video{width:100%;display:block;max-height:78vh;background:#000}
dialog .bar{display:flex;justify-content:space-between;align-items:center;padding:10px 16px}dialog .bar button{background:#2a3342;color:#fff;border:0;border-radius:999px;padding:6px 16px;cursor:pointer}
#lb{position:fixed;inset:0;background:#000d;display:none;align-items:center;justify-content:center;z-index:50;cursor:zoom-out}#lb.on{display:flex}#lb img{max-width:96vw;max-height:94vh;border-radius:8px}
#none{display:none;text-align:center;color:var(--muted);padding:40px}mark{background:#ffe27a;color:#000;border-radius:3px}
#totop{position:fixed;right:20px;bottom:20px;display:none}
@media(max-width:900px){nav.toc{display:none}.hero{padding:22px}header.top h1{display:none}}
@media print{body{background:#fff;color:#000}header.top,nav.toc,#totop,.watch,dialog,#lb{display:none!important}.layout{display:block;padding:0}
section.card{box-shadow:none;border:0;padding:6px 0;page-break-inside:avoid}.hero{background:none;color:#000;box-shadow:none;padding:0}.hero h2{color:#2f6fed}
figure img{box-shadow:none;cursor:auto}.vgrid{display:none}.pdfvideo{display:block!important}}
.pdfvideo{display:none;background:var(--soft);padding:8px 12px;border-radius:8px;margin:8px 0}
"""

JS = r"""
const $=s=>document.querySelector(s),$$=s=>[...document.querySelectorAll(s)];
const root=document.documentElement;
function setTheme(t){root.dataset.theme=t;localStorage.setItem('daqManualTheme',t);$('#theme').textContent=t==='dark'?UI.light:UI.dark}
setTheme(localStorage.getItem('daqManualTheme')||(matchMedia('(prefers-color-scheme: dark)').matches?'dark':'light'));
$('#theme').onclick=()=>setTheme(root.dataset.theme==='dark'?'light':'dark');
// scroll spy
const links=$$('nav.toc a'),secs=links.map(a=>$(a.getAttribute('href')));
const spy=new IntersectionObserver(es=>{es.forEach(e=>{if(e.isIntersecting){links.forEach(l=>l.classList.toggle('active',l.getAttribute('href')==='#'+e.target.id))}})},{rootMargin:'-20% 0px -70% 0px'});
secs.forEach(s=>s&&spy.observe(s));
// lightbox
const lb=$('#lb');$$('figure img').forEach(i=>i.onclick=()=>{$('#lb img').src=i.src;lb.classList.add('on')});lb.onclick=()=>lb.classList.remove('on');
addEventListener('keydown',e=>{if(e.key==='Escape')lb.classList.remove('on')});
// video dialog: every video is stored once and opened at the right moment
const dlg=$('#vd'),vid=$('#vd video'),urls={};
function b64blob(b64,mime){const bin=atob(b64),a=new Uint8Array(bin.length);for(let i=0;i<bin.length;i++)a[i]=bin.charCodeAt(i);return URL.createObjectURL(new Blob([a],{type:mime}))}
function play(name,t){
  const v=VIDEOS[name];if(!urls[name])urls[name]={mp4:b64blob(v.mp4,'video/mp4'),vtt:b64blob(btoa(unescape(encodeURIComponent(v.vtt))),'text/vtt')};
  $('#vd .title').textContent=v.title;vid.innerHTML='';vid.src=urls[name].mp4;
  const tr=document.createElement('track');tr.kind='subtitles';tr.srclang=UI.lang;tr.label=UI.lang;tr.default=true;tr.src=urls[name].vtt;vid.appendChild(tr);
  vid.onloadedmetadata=()=>{vid.currentTime=t||0;vid.play().catch(()=>{});if(vid.textTracks[0])vid.textTracks[0].mode='showing'};
  dlg.showModal();
}
$$('[data-video]').forEach(b=>b.onclick=()=>play(b.dataset.video,parseFloat(b.dataset.t||0)));
$('#vd .bar button').onclick=()=>{vid.pause();dlg.close()};dlg.addEventListener('close',()=>vid.pause());
dlg.addEventListener('click',e=>{if(e.target===dlg){vid.pause();dlg.close()}});
// search
const q=$('#q'),cards=$$('section.card');
const orig=cards.map(c=>c.innerHTML);
q.oninput=()=>{
  const t=q.value.trim().toLowerCase();let n=0;
  cards.forEach((c,i)=>{const hit=!t||c.textContent.toLowerCase().includes(t);c.style.display=hit?'':'none';if(links[i])links[i].classList.toggle('hidden',!hit);if(hit)n++});
  $('#none').style.display=n?'none':'block';
};
// back to top
const tt=$('#totop');addEventListener('scroll',()=>{tt.style.display=scrollY>600?'block':'none'});tt.onclick=()=>scrollTo({top:0});
"""

def data_uri(path, mime):
    return f"data:{mime};base64," + base64.b64encode(open(path, "rb").read()).decode()


def srt_time(t):
    ms = int(round(t * 1000)); h, ms = divmod(ms, 3600000); m, ms = divmod(ms, 60000); s, ms = divmod(ms, 1000)
    return f"{h:02}:{m:02}:{s:02},{ms:03}"


def make_video(outdir, imgdir, size, name, title, slides, seconds=6):
    tmp = os.path.join(outdir, "_frames_" + name); os.makedirs(tmp, exist_ok=True)
    font = ImageFont.truetype(FONT, size) if FONT else None
    W, H = 1280, 800
    srt = []
    for i, (img, cap) in enumerate(slides):
        im = Image.open(os.path.join(imgdir, img + ".png")).convert("RGB")
        im.thumbnail((W, H - 110)); canvas = Image.new("RGB", (W, H), (24, 28, 36))
        canvas.paste(im, ((W - im.width) // 2, 0))
        d = ImageDraw.Draw(canvas)
        d.rectangle([0, H - 110, W, H], fill=(16, 18, 24))
        spaced = " " in cap
        lines, line = [], ""
        for word in (cap.split(" ") if spaced else list(cap)):
            trial = (line + " " + word) if (line and spaced) else line + word
            if d.textlength(trial, font=font) > W - 60:
                lines.append(line); line = word
            else:
                line = trial
        lines.append(line)
        for k, l in enumerate(lines[:2]):
            d.text((30, H - 100 + k * 44), l, font=font, fill=(255, 255, 255))
        canvas.save(os.path.join(tmp, f"f{i:02}.png"))
        srt.append(f"{i + 1}\n{srt_time(i * seconds)} --> {srt_time((i + 1) * seconds - 0.1)}\n{cap}\n")
    vdir = os.path.join(outdir, "videos"); os.makedirs(vdir, exist_ok=True)
    srt_text = "\n".join(srt)
    open(os.path.join(vdir, name + ".srt"), "w", encoding="utf-8").write(srt_text)
    open(os.path.join(vdir, name + ".vtt"), "w", encoding="utf-8").write("WEBVTT\n\n" + srt_text.replace(",", "."))
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", f"1/{seconds}", "-i", os.path.join(tmp, "f%02d.png"),
                    "-vf", "fps=10,format=yuv420p", "-c:v", "libx264", "-movflags", "+faststart", os.path.join(vdir, name + ".mp4")], check=True)
    shutil.rmtree(tmp)


def build_html(c, imgdir, outdir, pdf, lang):
    import json
    S = c.STR; U = UI[lang]
    vdir = os.path.join(outdir, "videos")
    vtitles = {v[0]: v[1] for v in c.VIDEOS}
    slide_of = {}  # video -> {image: start seconds}
    for name, _title, slides in c.VIDEOS:
        slide_of[name] = {img: i * 6 for i, (img, _cap) in reversed(list(enumerate(slides)))}
    logos = "".join("<img src='%s'>" % data_uri(os.path.join(HERE, "..", "..", "resources", "logos", n + ".png"), "image/png") for n in ("hbk", "tolsolution", "opendaq"))
    h = [f"<!doctype html><html lang='{S['lang']}'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>"
         f"<title>{html.escape(S['title'])}</title><style>{CSS}</style><body>",
         f"<header class='top'><div class='brand'>{logos}</div><h1>{html.escape(S['title'])}</h1>"
         f"<input id='q' type='search' placeholder='{html.escape(U['search'])}'>"
         f"<a class='btn' href='{U['other_file']}'>{html.escape(U['other'])}</a><button class='btn' id='theme'></button></header>",
         "<div class='layout'><nav class='toc'>"]
    titles = [U["videos"]] + [s[0] for s in c.SECTIONS]
    for i, t in enumerate(titles): h.append(f"<a href='#s{i}'>{html.escape(t)}</a>")
    h.append("</nav><main>")
    h.append(f"<div class='hero'><h2>{html.escape(S['title'])}</h2><p>{html.escape(S['tagline'])}</p><p class='note'>{html.escape(S['note'])}</p></div>")
    # video library: every video exactly once
    h.append(f"<section class='card' id='s0'><h2>{html.escape(U['videos'])}</h2><p class='intro'>{html.escape(U['video_hint'])}</p><div class='vgrid'>")
    for name, title, slides in c.VIDEOS:
        h.append(f"<div class='vcard' data-video='{name}'><b>▶ {html.escape(title)}</b><span>{len(slides)} {html.escape(U['steps'])}</span></div>")
    h.append("</div><div class='pdfvideo'>" + html.escape(U["pdf_video"]) + "</div></section>")
    for i, (title, intro, figs, bullets, video) in enumerate(c.SECTIONS, start=1):
        h.append(f"<section class='card' id='s{i}'><h2>{html.escape(title)}</h2>")
        if intro: h.append(f"<p class='intro'>{html.escape(intro)}</p>")
        if video:
            first = next((img for img, _ in figs if img in slide_of[video]), None)
            t = slide_of[video].get(first, 0)
            h.append(f"<button class='watch' data-video='{video}' data-t='{t}'>{html.escape(U['play'])} <small>{html.escape(vtitles[video])} · {t // 60}:{t % 60:02d}</small></button>")
        for img, cap in figs:
            h.append(f"<figure><img loading='lazy' src='{data_uri(os.path.join(imgdir, img + '.png'), 'image/png')}' alt='{html.escape(cap)}'><figcaption>{S['figure']}: {html.escape(cap)}</figcaption></figure>")
        if bullets: h.append("<ul>" + "".join(f"<li>{html.escape(b)}</li>" for b in bullets) + "</ul>")
        h.append("</section>")
    h.append(f"<div id='none'>{html.escape(U['none'])}</div></main></div><button class='btn' id='totop'>↑ {html.escape(U['top'])}</button>")
    h.append("<div id='lb'><img></div>")
    h.append(f"<dialog id='vd'><div class='bar'><b class='title'></b><button>{html.escape(U['close'])}</button></div><video controls playsinline></video></dialog>")
    if not pdf:
        videos = {}
        for name, title, _ in c.VIDEOS:
            videos[name] = {"title": title, "mp4": base64.b64encode(open(os.path.join(vdir, name + ".mp4"), "rb").read()).decode(),
                            "vtt": open(os.path.join(vdir, name + ".vtt"), encoding="utf-8").read()}
        h.append("<script>const UI=" + json.dumps({"lang": S["lang"], "dark": U["dark"], "light": U["light"]}) + ";const VIDEOS=" + json.dumps(videos) + ";" + JS + "</script>")
    h.append("</body></html>")
    return "\n".join(h)


def main():
    for lang, module, imgname in LANGS:
        c = importlib.import_module(module)
        outdir = os.path.join(OUT, lang); os.makedirs(outdir, exist_ok=True)
        imgdir = os.path.join(HERE, imgname)
        for v in c.VIDEOS: make_video(outdir, imgdir, c.STR["caption_font_size"], *v)
        base = f"DAQ_Studio_Manual_{lang}"
        open(os.path.join(outdir, base + ".html"), "w", encoding="utf-8").write(build_html(c, imgdir, outdir, False, lang))
        pdf_html = os.path.join(outdir, "_pdf.html"); open(pdf_html, "w", encoding="utf-8").write(build_html(c, imgdir, outdir, True, lang))
        script = ("const {chromium}=require('playwright');(async()=>{const b=await chromium.launch();const p=await b.newPage();"
                  "await p.goto('file://'+process.argv[1]);await p.pdf({path:process.argv[2],format:'A4',printBackground:true,"
                  "margin:{top:'14mm',bottom:'14mm',left:'12mm',right:'12mm'}});await b.close();})()")
        subprocess.run(["node", "-e", script, os.path.abspath(pdf_html), os.path.abspath(os.path.join(outdir, base + ".pdf"))], check=True)
        os.remove(pdf_html)
        print("built", lang)


main()
