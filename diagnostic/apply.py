from pathlib import Path
import shutil,sys
root=Path(sys.argv[1])
p=root/'ESP32-S3_Square_Display-NMEA'/'src'/'main.cpp'
s=p.read_text()
marker='    // Initialize RGB565 binary image decoder'
assert marker in s and 'void loop() {' in s and 'diagnostic_begin' not in s
s=s[:s.index(marker)]+'    diagnostic_begin();\n}\n\nvoid loop() {\n    diagnostic_poll();\n    Lvgl_Loop();\n    power_key_loop();\n    delay(1);\n}\n'
s='void diagnostic_begin();\nvoid diagnostic_poll();\n'+s
p.write_text(s)
shutil.copy2(Path(__file__).with_name('diagnostic.cpp'),p.parent/'diagnostic.cpp')
