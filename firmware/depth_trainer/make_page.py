# Packs app.html into page.h. Run it after every change of app.html:  python make_page.py
import gzip, hashlib
page = open("app.html", "rb").read().rstrip()
gz = gzip.compress(page, 9, mtime=0); tag = hashlib.md5(gz).hexdigest()[:12]
out = "// Made from app.html by make_page.py - do not edit, change app.html instead.\n#pragma once\n#define PAGE_TAG \"\\\"%s\\\"\"\nconst uint8_t PAGE_GZ[] PROGMEM = {\n" % tag
out += "\n".join(",".join(str(b) for b in gz[i:i + 32]) + "," for i in range(0, len(gz), 32)) + "\n};\n"
open("page.h", "w", newline="\n").write(out)
print(len(page), "->", len(gz), "bytes")
