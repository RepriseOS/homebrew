import os
import subprocess
import sys
import zipfile

with zipfile.ZipFile(sys.argv[1]) as jar:
    manifest = jar.read("META-INF/MANIFEST.MF").decode("utf-8").replace("\r\n ", "")
    fields = dict(line.split(": ", 1) for line in manifest.splitlines() if ": " in line)
    icon = fields.get("MIDlet-Icon") or fields["MIDlet-1"].split(",")[1].strip()
    image = jar.read(icon.lstrip("/"))

subprocess.run([os.environ.get("MAGICK", "magick"), "png:-", "-background", "white", "-alpha", "remove",
                "-alpha", "off", "-scale", "48x48", "-gravity", "center",
                "-extent", "55x55", "-strip", "PNG24:" + sys.argv[2]], input=image, check=True)
