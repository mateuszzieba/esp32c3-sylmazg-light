from pathlib import Path
p=Path(__file__).resolve().parents[1]
html=(p/'android/assets/index.html').read_text(encoding="utf-8")
setup=(p/'firmware/setup.html').read_text(encoding="utf-8")
assert ')SLHTML"' not in html and ')SLHTML"' not in setup
(p/'firmware/web_ui.h').write_text('#pragma once\n#include <Arduino.h>\nstatic const char WEB_UI[] PROGMEM=R"SLHTML('+html+')SLHTML";\nstatic const char SETUP_UI[] PROGMEM=R"SLHTML('+setup+')SLHTML";\n',encoding="utf-8")
