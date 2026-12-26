# Isolate UI interaction tests, including menus and keyboard focus, from the user's desktop.
import ctypes as c, subprocess,os,sys,time
from pathlib import Path
u=c.WinDLL('user32.dll',use_last_error=True)
u.CreateDesktopW.restype=c.c_void_p
u.CloseDesktop.argtypes=[c.c_void_p]
name='DTLocalTest'+str(os.getpid())
desk=u.CreateDesktopW(name,None,None,0,0x1ff,None)
if not desk:raise c.WinError(c.get_last_error())
try:
    startup=subprocess.STARTUPINFO()
    startup.lpDesktop=name
    result=subprocess.run([sys.executable,'-u','-X','utf8']+sys.argv[1:],startupinfo=startup,timeout=45)
    sys.exit(result.returncode)
finally:
    u.CloseDesktop(desk)
