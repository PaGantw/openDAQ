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

CSS = """body{font-family:'Noto Sans CJK TC','Microsoft JhengHei','Segoe UI',sans-serif;max-width:980px;margin:0 auto;padding:32px;color:#1d2430;line-height:1.75}
h1{font-size:34px;border-bottom:4px solid #2f6fed;padding-bottom:10px}h2{margin-top:44px;color:#2f6fed;border-left:6px solid #2f6fed;padding-left:12px;page-break-after:avoid}
figure{margin:18px 0;text-align:center;page-break-inside:avoid}figure img{max-width:100%;border:1px solid #d5dbe6;border-radius:6px;box-shadow:0 2px 8px #0002}
figcaption{font-size:14px;color:#5a6577;margin-top:6px}.video{background:#eef3ff;border-radius:8px;padding:12px;margin:16px 0;page-break-inside:avoid}
.video video{width:100%;border-radius:6px}.toc a{text-decoration:none}.note{font-size:13px;color:#5a6577}ul{padding-left:22px}"""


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


def build_html(c, imgdir, outdir, pdf):
    S = c.STR
    titles = {v[0]: v[1] for v in c.VIDEOS}
    logos = "".join("<img src='%s' style='height:54px;margin:0 18px'>" % data_uri(os.path.join(HERE, "..", "..", "resources", "logos", n + ".png"), "image/png")
                    for n in ("hbk", "tolsolution", "opendaq"))
    parts = [f"<!doctype html><html lang='{S['lang']}'><meta charset='utf-8'><title>{html.escape(S['title'])}</title><style>{CSS}</style><body>",
             f"<div style='text-align:center;margin-bottom:18px'>{logos}</div>",
             f"<h1>{html.escape(S['title'])}</h1><p>{html.escape(S['tagline'])}<br><span class='note'>{html.escape(S['note'])}</span></p>",
             f"<h3>{html.escape(S['toc'])}</h3><ul class='toc'>"]
    for i, s in enumerate(c.SECTIONS): parts.append(f"<li><a href='#s{i}'>{html.escape(s[0])}</a></li>")
    parts.append("</ul>")
    for i, (title, intro, figs, bullets, video) in enumerate(c.SECTIONS):
        parts.append(f"<h2 id='s{i}'>{html.escape(title)}</h2>")
        if intro: parts.append(f"<p>{html.escape(intro)}</p>")
        for img, cap in figs:
            parts.append(f"<figure><img src='{data_uri(os.path.join(imgdir, img + '.png'), 'image/png')}'><figcaption>{S['figure']}: {html.escape(cap)}</figcaption></figure>")
        if bullets: parts.append("<ul>" + "".join(f"<li>{html.escape(b)}</li>" for b in bullets) + "</ul>")
        if video:
            t = html.escape(titles[video])
            if pdf:
                parts.append(f"<div class='video'>▶ {t}{html.escape(S['video_in_pdf'].format(v=video))}</div>")
            else:
                vdir = os.path.join(outdir, "videos")
                parts.append(f"<div class='video'><b>▶ {t}</b><video controls preload='metadata' src='{data_uri(os.path.join(vdir, video + '.mp4'), 'video/mp4')}'>"
                             f"<track kind='subtitles' srclang='{S['lang']}' label='{S['subtitle_label']}' default src='{data_uri(os.path.join(vdir, video + '.vtt'), 'text/vtt')}'></video></div>")
    parts.append("</body></html>")
    return "\n".join(parts)


def main():
    for lang, module, imgname in LANGS:
        c = importlib.import_module(module)
        outdir = os.path.join(OUT, lang); os.makedirs(outdir, exist_ok=True)
        imgdir = os.path.join(HERE, imgname)
        for v in c.VIDEOS: make_video(outdir, imgdir, c.STR["caption_font_size"], *v)
        base = f"DAQ_Studio_Manual_{lang}"
        open(os.path.join(outdir, base + ".html"), "w", encoding="utf-8").write(build_html(c, imgdir, outdir, False))
        pdf_html = os.path.join(outdir, "_pdf.html"); open(pdf_html, "w", encoding="utf-8").write(build_html(c, imgdir, outdir, True))
        script = ("const {chromium}=require('playwright');(async()=>{const b=await chromium.launch();const p=await b.newPage();"
                  "await p.goto('file://'+process.argv[1]);await p.pdf({path:process.argv[2],format:'A4',printBackground:true,"
                  "margin:{top:'14mm',bottom:'14mm',left:'12mm',right:'12mm'}});await b.close();})()")
        subprocess.run(["node", "-e", script, os.path.abspath(pdf_html), os.path.abspath(os.path.join(outdir, base + ".pdf"))], check=True)
        os.remove(pdf_html)
        print("built", lang)


main()
