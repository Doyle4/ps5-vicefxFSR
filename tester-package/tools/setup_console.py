"""One-time console setup for the ps5-fg tester builds, over the console's FTP server:
  - copies YOUR Lossless.dll (Lossless Scaling 3.3.0.0 or 3.2.2.0, from your Steam copy) to /data/viceFx/ps5-lsfg/Lossless.dll
    (checked here first: other versions are refused - the payload checks it again),
  - sets the settings the 40->120 build expects (folders in /data/viceFx, ViceFX's one folder): ps5-fg-mvfg (its own motion-vector frame
    generation; without it the 120 build runs Lossless Scaling), ps5-fg-nosuspend (a driver speed switch),
    ps5-fg-flow75 (Lossless Scaling's quality setting). The 30->60 build ignores them.

usage: python setup_console.py <console-ip> <path to Lossless.dll> [--port 2121]
       python setup_console.py <console-ip> --flags list | set NAME | clear NAME
       python setup_console.py <console-ip> --uninstall     (removes /data/viceFx, and the ps5-fg* / ps5-lsfg /
                                                             ps5-framegen-logs entries older builds left in /data)
"""
import ftplib, io, sys

DLLS = {(7521280, 0xF472BFAC9B8E3813): "3.2.2.0", (6267904, 0x84594785D3F24EA3): "3.3.0.0"}
ROOT = "/data/viceFx"  # every ViceFX file (builds from 12-21 on; older ones used /data itself)
FLAGS = ["mvfg", "nosuspend", "flow75"]

args = [x for x in sys.argv[1:]]
port = 2121
if "--port" in args:
    i = args.index("--port"); port = int(args[i + 1]); del args[i:i + 2]
if len(args) < 2:
    sys.exit(__doc__)
host = args[0]

def fnv(d):
    h = 0xCBF29CE484222325
    for b in d:
        h = ((h ^ b) * 0x100000001B3) & 0xFFFFFFFFFFFFFFFF
    return h

def connect():
    f = ftplib.FTP()
    f.connect(host, port, timeout=20)
    f.login()
    f.set_pasv(True)
    return f

def data_entries(f, folder=ROOT):
    lines = []
    try:
        f.retrlines("LIST " + folder, lines.append)
    except ftplib.error_perm:
        return []  # no such folder yet
    return [(l[0], l.split()[-1]) for l in lines if l.strip() and l.split()[-1] not in (".", "..")]

def make_root(f):
    try:
        f.sendcmd("MKD " + ROOT)
    except ftplib.error_perm:
        pass  # there already

def remove_tree(f, path):
    for t, n in data_entries(f, path):
        if t == "d":
            remove_tree(f, path + "/" + n)
        else:
            try:
                f.delete(path + "/" + n)
            except ftplib.error_perm:
                pass
    try:
        f.sendcmd("RMD " + path)
    except ftplib.error_perm:
        pass

if args[1] == "--flags":
    f = connect()
    present = sorted(n for t, n in data_entries(f) if t == "d" and n.startswith("ps5-fg-"))
    if len(args) < 3 or args[2] == "list":
        print("settings:", " ".join(p[len("ps5-fg-"):] for p in present) or "(none)")
    elif args[2] in ("set", "clear") and len(args) > 3:
        name = "ps5-fg-" + args[3]
        if args[2] == "set":
            make_root(f)
            print(name + ": already set" if name in present else f.sendcmd("MKD " + ROOT + "/" + name))
        else:
            print(f.sendcmd("RMD " + ROOT + "/" + name) if name in present else name + ": was not set")
    else:
        sys.exit(__doc__)
    f.quit()
    sys.exit(0)

if args[1] == "--uninstall":
    f = connect()
    for t, n in data_entries(f, "/data"):  # what builds before 12-21 left in /data itself
        if n == "ps5-fg" or n.startswith("ps5-fg-") or n == "ps5-lsfg" or n == "ps5-framegen-logs":
            if t == "d":
                remove_tree(f, "/data/" + n)
            else:
                f.delete("/data/" + n)
            print("removed", "/data/" + n)
    if data_entries(f, "/data") and any(n == "viceFx" for t, n in data_entries(f, "/data")):
        remove_tree(f, ROOT)
        print("removed", ROOT)
    f.quit()
    sys.exit(0)

dll = open(args[1], "rb").read()
version = DLLS.get((len(dll), fnv(dll)))
if not version:
    sys.exit("This Lossless.dll (%d bytes, id %016x) is neither Lossless Scaling 3.3.0.0's nor 3.2.2.0's. "
             "Only those versions are supported." % (len(dll), fnv(dll)))
print("Lossless.dll: Lossless Scaling %s - OK" % version)
f = connect()
make_root(f)
names = [n for t, n in data_entries(f)]
if "ps5-lsfg" not in names:
    f.sendcmd("MKD /data/viceFx/ps5-lsfg")
f.storbinary("STOR /data/viceFx/ps5-lsfg/Lossless.dll", io.BytesIO(dll))
print("copied to /data/viceFx/ps5-lsfg/Lossless.dll")
for fl in FLAGS:
    n = "ps5-fg-" + fl
    print(n + ": already set" if n in names else (f.sendcmd("MKD " + ROOT + "/" + n), n + ": set")[1])
f.quit()
print("done - see README.md for how to start it")
