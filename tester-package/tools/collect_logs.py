"""Collect the ps5-fg logs from the console (FTP, read-only) into a zip next to this script, to send back with your
report. It takes the text logs in /data/viceFx/ps5-framegen-logs (and the ps5-*.txt older builds left in /data) and lists
the settings (/data/viceFx/ps5-fg-*); nothing on the console is changed.

usage: python collect_logs.py <console-ip> [--port 2121]
"""
import ftplib, io, os, sys, time, zipfile

if len(sys.argv) < 2:
    sys.exit(__doc__)
host = sys.argv[1]
port = int(sys.argv[sys.argv.index("--port") + 1]) if "--port" in sys.argv else 2121
f = ftplib.FTP()
f.connect(host, port, timeout=20)
f.login()
f.set_pasv(True)
def listing(folder):
    lines = []
    try:
        f.retrlines("LIST " + folder, lines.append)
    except ftplib.error_perm:
        return []
    return [(l[0], l.split()[-1]) for l in lines if l.strip()]
ROOT = "/data/viceFx"
flags = sorted(n[len("ps5-fg-"):] for t, n in listing(ROOT) if t == "d" and n.startswith("ps5-fg-"))
logs = [ROOT + "/ps5-framegen-logs/" + n for t, n in listing(ROOT + "/ps5-framegen-logs") if t != "d" and n.endswith(".txt")]
logs += ["/data/" + n for t, n in listing("/data") if t != "d" and n.startswith("ps5-") and n.endswith(".txt")]
here = os.path.dirname(os.path.abspath(__file__))
zpath = os.path.join(here, "ps5-fg-logs-%s.zip" % time.strftime("%Y%m%d-%H%M%S"))
with zipfile.ZipFile(zpath, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("settings.txt", "settings: " + (" ".join(flags) or "(none)") + "\n")
    for p in logs:
        n = ("old-" if not p.startswith(ROOT) else "") + p.rsplit("/", 1)[-1]
        b = io.BytesIO()
        try:
            f.retrbinary("RETR " + p, b.write)
        except ftplib.all_errors as e:
            print("skipped", n, e)
            continue
        if b.tell() > 20 * 1024 * 1024:
            print("skipped", n, "(over 20 MB)")
            continue
        z.writestr(n, b.getvalue())
        print("got", n, b.tell(), "bytes")
    sent = os.path.join(here, "logs")
    if os.path.isdir(sent):
        for n in sorted(os.listdir(sent)):
            z.write(os.path.join(sent, n), "pc-" + n)
f.quit()
print("saved", zpath)
