from pathlib import Path
import re, shutil, sys
root = Path(sys.argv[1]).resolve()
p = root / 'ESP32-S3_Square_Display-NMEA' / 'src' / 'main.cpp'
decoder = Path(__file__).resolve().with_name('diagnostic.cpp')
print('Upstream root:', root, flush=True)
print('Target:', p, flush=True)
print('Decoder:', decoder, flush=True)
if not p.is_file():
    sys.exit('ERROR: upstream main.cpp not found; directories: ' + str(list(root.iterdir())))
if not decoder.is_file():
    sys.exit('ERROR: diagnostic.cpp missing from checkout')
s = p.read_text(encoding='utf-8-sig')
marker = re.search(r'(?m)^\s*// Initialize RGB565 binary image decoder[^\n]*', s)
if not marker:
    sys.exit('ERROR: expected hardware initialization boundary missing; upstream revision needs review')
if not re.search(r'void\s+loop\s*\(\s*\)\s*\{', s):
    sys.exit('ERROR: upstream loop signature changed')
if 'diagnostic_begin' in s:
    sys.exit('ERROR: source already patched')
if 'Lvgl_Init();' not in s[:marker.start()]:
    sys.exit('ERROR: LVGL initialization not found before patch boundary')
patched = 'void diagnostic_begin();\nvoid diagnostic_poll();\n' + s[:marker.start()] + '\n    diagnostic_begin();\n}\n\nvoid loop() {\n    diagnostic_poll();\n    Lvgl_Loop();\n    power_key_loop();\n    delay(1);\n}\n'
p.write_text(patched, encoding='utf-8')
shutil.copy2(decoder, p.parent / 'diagnostic.cpp')
print('SUCCESS: diagnostic patch applied', flush=True)

# Enable the larger diagnostic font in the shared LVGL configuration.
configs = list((p.parent.parent).rglob('lv_conf.h'))
for config in configs:
    original = config.read_text(encoding='utf-8-sig')
    updated = re.sub(r'(?m)^(\s*#\s*define\s+LV_FONT_MONTSERRAT_20\s+)0\b', r'\g<1>1', original)
    if updated != original:
        config.write_text(updated, encoding='utf-8')
        print('Enabled 20px font:', config, flush=True)
