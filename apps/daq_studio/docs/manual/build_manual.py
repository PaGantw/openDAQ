#!/usr/bin/env python3
"""Builds the DAQ Studio user manual (HTML + PDF) and the subtitled tutorial videos from docs/manual/img.
Usage: build_manual.py <output-folder>      (needs Pillow, ffmpeg, playwright+chromium for the PDF)
Screenshots come from the daq_studio_manual_shots tool; videos are slideshows of them with burned-in captions + .srt."""
import base64, html, os, shutil, subprocess, sys
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
IMG = os.path.join(HERE, "img")
OUT = sys.argv[1] if len(sys.argv) > 1 else "manual_out"
FONT = next((p for p in ["/usr/share/fonts/opentype/noto/NotoSansCJK-Bold.ttc",
                         "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
                         "C:/Windows/Fonts/msjhbd.ttc"] if os.path.exists(p)), None)

# ---- videos: (file, title, [(image, caption)]) --------------------------------------------------
VIDEOS = [
    ("v1_connect_and_view", "影片 1：連線裝置並即時觀看", [
        ("01_welcome", "啟動 DAQ Studio：上方是工具列（②），左邊是「裝置與通道」（④）"),
        ("02_add_device", "按「新增裝置」→ 搜尋區網裝置，或直接輸入位址，例如 daq.lt://169.254.61.22/stream"),
        ("03_live", "按「開始擷取」，波形圖、數值顯示、通道表會同時更新（③）"),
        ("05_channel_table", "在通道表可以勾選顯示、設定縮放 a / 偏移 b、歸零（Tare）與上下限"),
    ]),
    ("v2_record_and_playback", "影片 2：錄製與回放分析", [
        ("06_recording_panel", "在「錄製」分頁選資料夾、檔名與格式（CSV / TDMS / HDF5 可複選）"),
        ("07_recording_running", "按「開始錄製」，畫面會顯示錄製時間與檔案大小；可設定分段與剩餘空間下限"),
        ("08_playback", "「檔案 → 開啟錄製檔」回放：點一下放游標 A，Shift＋點一下放游標 B，下方表格即時算出統計值"),
    ]),
    ("v3_analysis_and_alarm", "影片 3：數學通道、警報與測試程序", [
        ("09_math_dialog", "「分析 → 數學通道」：用公式或濾波器建立新通道，不需要寫程式"),
        ("10_alarms", "在「警報」分頁設定上下限，超限時狀態列與表格會標紅"),
        ("11_sequence_editor", "「測試程序」分頁：新增步驟（等待、判斷範圍、判斷平均值…）"),
        ("12_sequence_result", "按「執行」後逐步顯示通過／失敗與實際量測值"),
        ("13_report_dialog", "把結果輸出成 PDF 報告"),
    ]),
    ("v4_explain_mode", "影片 4：說明模式——看這個功能怎麼寫程式", [
        ("03_live", "按工具列的「說明模式」，再點任何一個面板或欄位；或在面板上按右鍵"),
        ("18_explain", "右邊的「程式說明」會顯示原理、C++ / Python 範例，還能直接執行範例"),
    ]),
]

# ---- manual content: (title, intro, [(image or None, caption)], [bullets], video-or-None) -------
SECTIONS = [
    ("1. 安裝與啟動", "DAQ Studio 是以 openDAQ 為基礎的量測軟體，協助您連接裝置、擷取、錄製與分析資料，同時也是學習 openDAQ 程式開發的工具。", [
        ("01_welcome", "主視窗。①　②工具列　④裝置與通道樹")],
     ["Windows：解壓縮安裝資料夾後執行 daq_studio.exe（或使用 Setup.exe 安裝）。",
      "第一次執行若啟用了使用者管理，會先出現登入視窗（見第 12 節）。",
      "介面語言預設為繁體中文，可在「檢視 → Language / 語言」切換為 English（重新啟動後生效）。"], None),
    ("2. 認識畫面", "畫面由工具列、可拖曳／浮動的面板與狀態列組成，排版會自動記住。", [
        ("04_panels", "面板可以拖出來浮動、並排或分頁；亮／暗主題在工具列右上角切換")],
     ["左側：裝置與通道樹，下方是所選項目的屬性。",
      "中央：「即時」分頁為波形圖、數值顯示、通道表；另有回放分頁。",
      "底部分頁：通道表、訊息紀錄、錄製、警報、測試程序。",
      "狀態列：擷取狀態、通道數與總取樣率、資料缺漏提示、警報數。"], None),
    ("3. 連接裝置", "支援區網自動搜尋與手動輸入位址；通道、取樣率等全部由裝置自動偵測，不需要事先設定機型。", [
        ("02_add_device", "「新增裝置」對話框：搜尋結果或手動位址")],
     ["按工具列「新增裝置」。搜尋到的裝置會列在清單中，雙擊即可連接。",
      "找不到時，直接輸入位址：daq.lt://<IP>/stream（WebSocket 串流）、daq.nd://<IP>（原生串流）、daq.opcua://<IP>。",
      "沒有實體裝置時，可按「模擬裝置」體驗全部功能。",
      "注意（BMX60）：同一時間只允許一個 openDAQ 串流，連著 DAQ Studio 時，裝置網頁會顯示 Streaming not possible。",
      "BMX60 的感測器種類與量程請在裝置自己的網頁設定。"], "v1_connect_and_view"),
    ("4. 即時擷取與面板", "按「開始擷取」後，各面板同步更新。", [
        ("03_live", "②工具列　③通道表　④裝置與通道")],
     ["波形圖：選時間範圍（秒）；點一下放游標 A、Shift＋點放游標 B；滾輪改變時間範圍；「暫停畫面」後可拖曳。",
      "數值顯示：大字顯示目前值，並顯示最小／最大／平均。",
      "另有儀表／棒狀圖、XY 圖與即時 FFT 頻譜（檢視選單新增）。",
      "資料有缺漏時，波形圖以分格（缺漏標示）顯示，狀態列會提示。"], "v1_connect_and_view"),
    ("5. 通道設定：縮放、歸零與上下限", "", [
        ("05_channel_table", "通道表：顯示、縮放、偏移、歸零、上下限")],
     ["縮放 a、偏移 b：顯示值 = a × 原始值 + b；可用兩點校正自動算出。",
      "兩點校正：在通道表對通道按右鍵 → 「兩點校正…」，輸入兩組「目前顯示」與「實際值」（可按「取目前值」），自動算出縮放與偏移，並清除歸零。",
      "歸零（Tare）：以目前值為零點；「全部歸零」「清除歸零」可一次處理所有通道。",
      "勾選「檢查上下限」並填入上下限，即產生警報。",
      "顯示值會同時用於面板、錄製與報告。"], "v1_connect_and_view"),
    ("6. 錄製", "支援手動錄製與觸發錄製；格式有 CSV、TDMS、HDF5（可複選）。", [
        ("06_recording_panel", "錄製面板：資料夾、檔名、格式、觸發、分段、剩餘空間"),
        ("07_recording_running", "錄製中：①顯示已錄製秒數與檔案大小")],
     ["錄製長度：不限，或指定秒數。",
      "觸發錄製：選通道、上升／下降邊緣與臨界值，並設定觸發前、觸發後的時間。",
      "分段：依時間或依檔案大小自動換檔（_part001、_part002…），各通道在同一時間點切換。",
      "剩餘空間下限：低於設定值自動停止，避免寫滿硬碟。",
      "「寫入量測資訊」會輸出 _info.json（設備、通道、縮放、Tare），HDF5 內也會有同樣內容。",
      "HDF5 可直接用 MATLAB / Python 讀取，詳見 docs/HDF5_MATLAB_zh-TW.md。"], "v2_record_and_playback"),
    ("7. 回放與統計", "開啟錄製檔，用游標量測任意區段。", [
        ("08_playback", "回放分頁：游標 A、B 與統計表（最小、最大、平均、RMS、峰峰值、缺漏）")],
     ["「檔案 → 開啟錄製檔」，支援 CSV、TDMS、HDF5。",
      "游標之間的統計值即時更新；可「匯出區段 CSV」。",
      "缺漏次數／缺漏時間欄位可在「檢視 → 顯示選項」開關。"], "v2_record_and_playback"),
    ("8. 數學通道與濾波器", "", [
        ("09_math_dialog", "數學通道對話框")],
     ["「分析 → 數學通道」：用公式（可引用其他通道）或濾波器建立新通道。",
      "新通道和一般通道一樣，可以顯示、錄製、設警報。",
      "數學／濾波以 openDAQ 功能方塊實作，右鍵「說明」可看到對應程式。"], "v3_analysis_and_alarm"),
    ("9. 警報", "", [
        ("10_alarms", "警報分頁：①超限紀錄")],
     ["在通道表為通道設定上下限即可啟用。",
      "超限時：狀態列顯示警報數、警報分頁記錄時間與通道。",
      "遲滯：警報解除前，數值要回到界限內多少（上下限間距的百分比），避免訊號在界限附近一直觸發。",
      "延遲：數值要連續超限多久才算警報。PDF 報告會依通道列出警報次數與最大／最小值，再列出最近 30 筆事件。"], "v3_analysis_and_alarm"),
    ("10. 測試程序與 PDF 報告", "把一連串檢查寫成測試程序，一鍵執行並輸出報告。", [
        ("11_sequence_editor", "測試程序編輯"),
        ("12_sequence_result", "執行結果：通過／失敗與實際量測值"),
        ("13_report_dialog", "報告輸出")],
     ["步驟類型：等待、檢查範圍、檢查平均值…；可載入／儲存程序檔。",
      "失敗的步驟會以紅色標示，下方顯示「測試程序有失敗的步驟」。",
      "報告為 A4 PDF，內含量測資訊、統計與測試結果（可加入缺漏統計）。"], "v3_analysis_and_alarm"),
    ("11. 專案檔", "", [],
     ["「檔案 → 儲存專案」會保存連線、通道設定、面板、警報與測試程序，下次開啟即可還原。"], None),
    ("12. 使用者與權限", "", [
        ("15_login", "登入視窗"),
        ("14_users", "使用者管理（管理者）")],
     ["三種角色：操作員（觀看與基本操作）、工程師（設定、錄製、分析）、管理者（含使用者管理）。",
      "密碼以加鹽雜湊儲存；第一次使用請先由管理者建立帳號。",
      "注意：建立第一位使用者後，之後每次啟動都必須登入，且最後一位管理員無法在畫面上刪除。要恢復免登入，請在使用者管理視窗按「停用登入…」（會刪除所有使用者），或關閉程式後刪除 %APPDATA%\\DAQ Studio\\DAQ Studio\\users.json。"], None),
    ("13. 說明模式：看這段程式怎麼寫", "本軟體的設計目的之一，是協助客戶開發 openDAQ。", [
        ("18_explain", "①程式說明面板：說明、範例、DAQ Studio 的寫法")],
     ["按工具列「說明模式」後點任何面板，或在面板／欄位上按右鍵選「說明」。",
      "「範例」分頁提供可複製、可直接執行的 C++ 範例；亦有 Python 版本。",
      "「DAQ Studio 的寫法」會顯示本軟體對應功能的原始碼位置。"], "v4_explain_mode"),
    ("14. 檢視選項與語言", "", [
        ("17_options", "顯示選項"),
        ("16_file_menu", "檔案選單")],
     ["顯示缺漏分格、畫圖是否畫全部取樣點（或限制最大點數）、回放表是否顯示缺漏統計。",
      "語言：檢視 → Language / 語言；也可用命令列 --language en。"], None),
    ("15. 疑難排解", "", [], [
        "找不到裝置：確認電腦與裝置在同一網段；link-local（169.254.x.x）裝置請直接輸入位址。",
        "連線被拒或網頁顯示 Streaming not possible：BMX60 一次只允許一個串流，請關閉其他連線。",
        "資料缺漏：多為接收端暫停所致（裝置端緩衝僅約 0.1–0.2 秒）；請避免錄製時操作大量 UI，改用有線網路與品質良好的網卡。",
        "錄製檔太大：改用 HDF5／TDMS，或啟用分段。"], None),
]


def b64(path):
    return "data:image/png;base64," + base64.b64encode(open(path, "rb").read()).decode()


def srt_time(t):
    ms = int(round(t * 1000)); h, ms = divmod(ms, 3600000); m, ms = divmod(ms, 60000); s, ms = divmod(ms, 1000)
    return f"{h:02}:{m:02}:{s:02},{ms:03}"


def make_video(name, title, slides, seconds=6):
    tmp = os.path.join(OUT, "_frames_" + name); os.makedirs(tmp, exist_ok=True)
    font = ImageFont.truetype(FONT, 30) if FONT else None
    W, H = 1280, 800
    srt = []
    for i, (img, cap) in enumerate(slides):
        im = Image.open(os.path.join(IMG, img + ".png")).convert("RGB")
        im.thumbnail((W, H - 110)); canvas = Image.new("RGB", (W, H), (24, 28, 36))
        canvas.paste(im, ((W - im.width) // 2, 0))
        d = ImageDraw.Draw(canvas)
        d.rectangle([0, H - 110, W, H], fill=(16, 18, 24))
        lines, line = [], ""
        for ch in cap:
            if d.textlength(line + ch, font=font) > W - 60: lines.append(line); line = ""
            line += ch
        lines.append(line)
        for k, l in enumerate(lines[:2]):
            d.text((30, H - 100 + k * 44), l, font=font, fill=(255, 255, 255))
        canvas.save(os.path.join(tmp, f"f{i:02}.png"))
        srt.append(f"{i + 1}\n{srt_time(i * seconds)} --> {srt_time((i + 1) * seconds - 0.1)}\n{cap}\n")
    open(os.path.join(OUT, "videos", name + ".srt"), "w", encoding="utf-8").write("\n".join(srt))
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-framerate", f"1/{seconds}", "-i", os.path.join(tmp, "f%02d.png"),
                    "-vf", "fps=10,format=yuv420p", "-c:v", "libx264", "-movflags", "+faststart",
                    os.path.join(OUT, "videos", name + ".mp4")], check=True)
    shutil.rmtree(tmp)


CSS = """body{font-family:'Noto Sans CJK TC','Microsoft JhengHei',sans-serif;max-width:980px;margin:0 auto;padding:32px;color:#1d2430;line-height:1.75}
h1{font-size:34px;border-bottom:4px solid #2f6fed;padding-bottom:10px}h2{margin-top:44px;color:#2f6fed;border-left:6px solid #2f6fed;padding-left:12px;page-break-after:avoid}
figure{margin:18px 0;text-align:center;page-break-inside:avoid}figure img{max-width:100%;border:1px solid #d5dbe6;border-radius:6px;box-shadow:0 2px 8px #0002}
figcaption{font-size:14px;color:#5a6577;margin-top:6px}.video{background:#eef3ff;border-radius:8px;padding:12px;margin:16px 0;page-break-inside:avoid}
.video video{width:100%;border-radius:6px}.toc a{text-decoration:none}.note{font-size:13px;color:#5a6577}ul{padding-left:22px}
@media print{.video video{display:none}.novid{display:block!important}}.novid{display:none;font-size:14px}"""


def build_html(pdf):
    titles = {v[0]: v[1] for v in VIDEOS}
    logos = "".join("<img src='data:image/png;base64,%s' style='height:54px;margin:0 18px'>" % base64.b64encode(open(os.path.join(HERE, "..", "..", "resources", "logos", n + ".png"), "rb").read()).decode() for n in ("hbk", "tolsolution", "opendaq"))
    parts = ["<!doctype html><html lang='zh-Hant'><meta charset='utf-8'><title>DAQ Studio 使用手冊</title><style>" + CSS + "</style><body>",
             "<div style='text-align:center;margin-bottom:18px'>" + logos + "</div>",
             "<h1>DAQ Studio 使用手冊</h1><p>以 openDAQ 為基礎的量測軟體：連線、擷取、錄製、分析與開發學習。"
             "<br><span class='note'>圖中紅框與數字標示本文所說明的位置。截圖為模擬裝置畫面；實機（BMX60）畫面待測試完成後補上。</span></p>",
             "<h3>目錄</h3><ul class='toc'>"]
    for i, s in enumerate(SECTIONS): parts.append(f"<li><a href='#s{i}'>{html.escape(s[0])}</a></li>")
    parts.append("</ul>")
    for i, (title, intro, figs, bullets, video) in enumerate(SECTIONS):
        parts.append(f"<h2 id='s{i}'>{html.escape(title)}</h2>")
        if intro: parts.append(f"<p>{html.escape(intro)}</p>")
        for img, cap in figs:
            src = b64(os.path.join(IMG, img + ".png"))
            parts.append(f"<figure><img src='{src}'><figcaption>圖：{html.escape(cap)}</figcaption></figure>")
        if bullets: parts.append("<ul>" + "".join(f"<li>{html.escape(b)}</li>" for b in bullets) + "</ul>")
        if video:
            t = html.escape(titles[video])
            if pdf:
                parts.append(f"<div class='video'>▶ {t}（影片檔：videos/{video}.mp4，附字幕 {video}.srt）</div>")
            else:
                parts.append(f"<div class='video'><b>▶ {t}</b><video controls preload='none' src='videos/{video}.mp4'>"
                             f"<track kind='subtitles' srclang='zh-Hant' label='繁體中文' default src='videos/{video}.vtt'></video></div>")
    parts.append("</body></html>")
    return "\n".join(parts)


def main():
    os.makedirs(os.path.join(OUT, "videos"), exist_ok=True)
    for v in VIDEOS: make_video(*v)
    # .vtt copies of the subtitles for browsers
    for v in VIDEOS:
        srt = open(os.path.join(OUT, "videos", v[0] + ".srt"), encoding="utf-8").read().replace(",", ".")
        open(os.path.join(OUT, "videos", v[0] + ".vtt"), "w", encoding="utf-8").write("WEBVTT\n\n" + srt)
    open(os.path.join(OUT, "DAQ_Studio_使用手冊.html"), "w", encoding="utf-8").write(build_html(False))
    pdf_html = os.path.join(OUT, "_pdf.html"); open(pdf_html, "w", encoding="utf-8").write(build_html(True))
    script = ("const {chromium}=require('playwright');(async()=>{const b=await chromium.launch();const p=await b.newPage();"
              "await p.goto('file://'+process.argv[1]);await p.pdf({path:process.argv[2],format:'A4',printBackground:true,"
              "margin:{top:'14mm',bottom:'14mm',left:'12mm',right:'12mm'}});await b.close();})()")
    subprocess.run(["node", "-e", script, os.path.abspath(pdf_html), os.path.abspath(os.path.join(OUT, "DAQ_Studio_使用手冊.pdf"))], check=True)
    os.remove(pdf_html)


main()
