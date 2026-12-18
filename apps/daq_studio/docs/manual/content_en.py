"""English text of the manual (same structure as content_zh.py)."""

VIDEOS = [
    ("v1_connect_and_view", "Video 1: Connect a device and watch live data", [
        ("01_welcome", "Start openDAQ Studio: toolbar on top (1), Devices and channels on the left (2)"),
        ("02_add_device", "Click Add device: pick a device found on the network, or type an address such as daq.lt://169.254.61.22/stream"),
        ("03_live", "Click Start acquisition: waveform, numeric display and channel table update together ((3) is the channel table)"),
        ("05_channel_table", "In the channel table: show or hide a channel, set scale a / offset b, tare, and limits"),
    ]),
    ("v2_record_and_playback", "Video 2: Record and play back", [
        ("06_recording_panel", "On the Record tab choose folder, file name and formats (CSV / TDMS / HDF5, any combination)"),
        ("07_recording_running", "Click Start recording: elapsed time and file size are shown; splitting and free-space limit are optional"),
        ("08_playback", "File > Open recording: click for cursor A, Shift+click for cursor B, the table below shows statistics"),
    ]),
    ("v3_analysis_and_alarm", "Video 3: Math channels, alarms and test sequences", [
        ("09_math_dialog", "Analysis > Math channel: build a new channel from a formula or a filter, no programming needed"),
        ("10_alarms", "Limits are set in the channel table; the Alarms tab has hysteresis, delay and the event log, and the status bar shows active alarms"),
        ("11_sequence_editor", "Test sequence tab: add steps (wait, check range, check average ...)"),
        ("12_sequence_result", "Click Run: every step shows pass or fail with the measured value"),
        ("13_report_dialog", "Write the result to a PDF report"),
    ]),
    ("v4_explain_mode", "Video 4: Explain mode - see how a feature is programmed", [
        ("03_live", "Click Explain mode in the toolbar and then any panel; or right-click a panel"),
        ("18_explain", "The code panel shows the background, C++ and Python examples, and lets you run them"),
    ]),
]

SECTIONS = [
    ("1. Install and start", "openDAQ Studio is a measurement program built on openDAQ. It connects to devices, acquires, records and analyzes data, and it also teaches how to program openDAQ.", [
        ("01_welcome", "Main window. (1) toolbar, (2) devices and channels tree")],
     ["Run Setup.exe and follow the wizard; start openDAQ Studio from the Start menu or the desktop shortcut. The portable zip runs from any folder (opendaq_studio.exe).",
      "Windows needs a 64-bit Windows 10 (1809 or later) or Windows 11. Setup.exe is not code-signed, so Windows may warn about an unknown publisher: click More info, then Run anyway.",
      "The first time you search for devices the Windows firewall may ask for permission: click Allow.",
      "If user management is on, a login window appears at start (see section 12).",
      "The language is chosen in View > Language (restart to apply): Traditional Chinese or English. The command line option --language en does the same."], None),
    ("2. The window", "The window consists of a toolbar, dockable panels and a status bar. The layout is remembered.", [
        ("04_panels", "Panels can be dragged out, floated, side by side or tabbed. The light/dark theme is switched at the top right")],
     ["Left: devices and channels tree; below it the properties of the selected item.",
      "Center: the Live tab with waveform, numeric display and channel table; playback tabs next to it.",
      "Bottom tabs: Channel table, Message log, Record, Alarms, Test sequence.",
      "Status bar: acquisition state, channel count and total sample rate, data-gap notice, alarm count."], None),
    ("3. Connect a device", "Devices are found on the local network or entered by address. Channels and sample rates are detected from the device, so nothing has to be configured per model.", [
        ("02_add_device", "Add device dialog: found devices or a manual address")],
     ["Click Add device in the toolbar. Found devices are listed; double-click one to connect.",
      "If nothing is found, type an address: daq.lt://<IP>/stream (WebSocket streaming), daq.nd://<IP> (native streaming).",
      "Without hardware, click Simulated devices to try every function.",
      "Note (BMX60): only one openDAQ stream is allowed at a time. While openDAQ Studio is connected, the device web page shows Streaming not possible.",
      "Sensor type and range of a BMX60 are set on the device's own web page."], "v1_connect_and_view"),
    ("4. Live acquisition and panels", "Click Start acquisition and all panels update together.", [
        ("03_live", "(1) toolbar (2) devices and channels (3) channel table (4) live view (waveform and values)")],
     ["Waveform: choose the time range; click for cursor A, Shift+click for cursor B; the mouse wheel changes the time range; pause the picture to drag it.",
      "Numeric display: large current value with minimum / maximum / mean.",
      "More panels - gauge, bar, XY plot and live FFT spectrum - are added from the View menu.",
      "When data is missing, the waveform is drawn in separate pieces and the status bar says so."], "v1_connect_and_view"),
    ("5. Channel settings: scale, tare and limits", "", [
        ("05_channel_table", "Channel table: show, scale, offset, tare, limits")],
     ["Scale a and offset b: displayed value = a x raw value + b.",
      "Two-point calibration: right-click a channel > Two-point calibration. Enter two pairs of 'shown now' and 'actual value' (the Take current value button helps); scale and offset are calculated and the tare is cleared.",
      "Tare: use the current value as zero. Tare all / Clear tare handle every channel at once.",
      "Tick Check limits and enter low and high limits to get alarms.",
      "The displayed values are what the panels, the recordings and the report use."], "v1_connect_and_view"),
    ("6. Recording", "Manual and triggered recording; formats CSV, TDMS and HDF5 (any combination).", [
        ("06_recording_panel", "Record panel: folder, name, formats, trigger, splitting, free space"),
        ("07_recording_running", "While recording: (1) shows elapsed time and file size")],
     ["Length: unlimited, or a number of seconds.",
      "Triggered recording: choose a channel, rising or falling edge and a level, and the time kept before and after the trigger.",
      "Splitting: by time or by file size the recording continues in _part001, _part002 ... with the same cut time for every channel.",
      "Minimum free space: recording stops by itself below the limit so the disk does not fill up.",
      "Write measurement info creates a _info.json (devices, channels, scaling, tare); HDF5 files contain the same information.",
      "HDF5 files open directly in MATLAB or Python, see docs/HDF5_MATLAB_zh-TW.md."], "v2_record_and_playback"),
    ("7. Playback and statistics", "Open a recording and measure any section with the cursors.", [
        ("08_playback", "Playback tab: cursors A and B and the statistics table (min, max, mean, RMS, peak-to-peak, gaps)")],
     ["File > Open recording; CSV, TDMS and HDF5 are supported.",
      "The statistics between the cursors update immediately; Export section CSV saves that section.",
      "The gap count and gap time columns are switched in View > Display options."], "v2_record_and_playback"),
    ("8. Math channels and filters", "", [
        ("09_math_dialog", "Math channel dialog")],
     ["Analysis > Math channel: build a new channel from a formula (using other channels) or a filter.",
      "The new channel behaves like any other: show it, record it, set alarms on it.",
      "Math and filters are openDAQ Studio's own calculation engine (not openDAQ function blocks); right-click > Help shows the description and examples."], "v3_analysis_and_alarm"),
    ("9. Alarms", "", [
        ("10_alarms", "Alarms tab: (1) the log of exceeded limits")],
     ["Set limits in the channel table to switch alarms on.",
      "When a limit is exceeded the status bar shows the alarm count and the Alarms tab logs time and channel.",
      "Hysteresis: how far inside the limits (percent of the span between them) a value must return before the alarm clears; this stops a signal that hovers around a limit from alarming over and over.",
      "Delay: how long a value must stay outside the limits before it counts. The PDF report lists, per channel, the number of alarms and the largest / smallest value, followed by the latest 30 events."], "v3_analysis_and_alarm"),
    ("10. Test sequences and PDF reports", "Write a series of checks as a test sequence, run it with one click and print a report.", [
        ("11_sequence_editor", "Editing a test sequence"),
        ("12_sequence_result", "Result: pass or fail with the measured value"),
        ("13_report_dialog", "Report dialog")],
     ["Step types: wait, check range, check average ...; sequences can be saved and loaded.",
      "A failed step is shown in red and the text 'The test sequence has failed steps' appears below.",
      "The report is an A4 PDF with the measurement info, statistics and test result (optionally with gap statistics)."], "v3_analysis_and_alarm"),
    ("11. Project files", "", [],
     ["File > Save project stores device connections, channel settings (including alarm limits), math channels and the dashboard layout; opening it restores them. Test sequences are not part of the project file: save and load them with the buttons on the Test sequence tab."], None),
    ("12. Users and permissions", "", [
        ("15_login", "Login window"),
        ("14_users", "User management (administrator)")],
     ["Three roles: Operator (can acquire, record and run test sequences), Engineer (can also change devices, channels, math channels and project files), Administrator (can also manage users).",
      "Accounts are optional: with no user at all the program needs no login. The first user has to be an administrator. Passwords are stored salted and hashed.",
      "Note: once the first user exists, every start needs a login, and the last administrator cannot be deleted in the window. To go back to no login, press Disable login... in the user management window (this deletes all users), or close the program and delete %APPDATA%\\openDAQ Studio\\openDAQ Studio\\users.json."], None),
    ("13. Explain mode: see how it is programmed", "One purpose of this program is to help customers develop with openDAQ.", [
        ("18_explain", "(1) code panel: description, examples, how openDAQ Studio does it")],
     ["Click Explain mode in the toolbar and then any panel, or right-click a panel or field and choose Help.",
      "The Examples tab has C++ examples that can be copied and run; there are Python versions too.",
      "The 'How openDAQ Studio does it' tab shows the source of the matching feature in this program.",
      "The help texts themselves are currently written in Traditional Chinese only; the code and examples are language-independent."], "v4_explain_mode"),
    ("14. Display options and language", "", [
        ("17_options", "Display options"),
        ("16_file_menu", "File menu")],
     ["Show gaps in the waveform, draw every sample point (or limit the maximum number of points), show gap statistics in the playback table.",
      "Language: View > Language; or --language en on the command line."], None),
    ("15. Troubleshooting", "", [], [
        "No device found: computer and device must be in the same network; if the device is not listed, type its address (for example a link-local 169.254.x.x device).",
        "Connection refused or the device page says Streaming not possible: a BMX60 allows one stream at a time, close other connections.",
        "Data gaps: mostly caused by a receiver that stalls (the device buffers only about 0.1 - 0.2 s). Use a wired network with a good adapter and avoid heavy UI work while recording.",
        "Recording files too large: use HDF5 or TDMS, or switch on splitting."], None),
]

STR = {
    "lang": "en", "title": "openDAQ Studio User Manual",
    "tagline": "A measurement program built on openDAQ: connect, acquire, record, analyze and learn to develop.",
    "note": "Red frames and numbers in the pictures mark the places the text talks about. Pictures show simulated devices.",
    "toc": "Contents", "figure": "Figure", "video_in_pdf": " (watch it in the HTML manual, or the file videos/{v}.mp4 with subtitles {v}.srt)",
    "subtitle_label": "English", "caption_font_size": 28,
}
