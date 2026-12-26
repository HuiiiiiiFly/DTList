from pathlib import Path
import ctypes as c, time, subprocess, os, sys
user=c.windll.user32
user.SetProcessDpiAwarenessContext(c.c_void_p(-4))
import win32gui as g,win32api as a,win32con as k,win32ui,win32process
from PIL import Image
root=Path(__file__).resolve().parents[1]
binary=root/'test'/'DT清单.exe'
data=binary.parent/'test-data'
replica=binary.parent/'test-backup'
def new_test():
    parent=binary.parent.resolve()
    assert parent==(root/'test').resolve() and parent.parent==root.resolve()
    for d in (data,replica):
        if d.exists():
            dst=parent/('before-'+d.name+'-'+str(time.time_ns()))
            assert d.resolve().parent==parent and dst.resolve().parent==parent and d.resolve().name in ['test-data','test-backup']
            d.rename(dst)
def find(test=True):
    return g.FindWindow('DTList.Preview.1' if test else 'DTList.Widget.1',None)
def sub(title):
    return g.FindWindow('DTList.Panel.1','DT清单 · '+title)
def start(exe=binary,test=True):
    assert not find(test)
    p=subprocess.Popen([str(exe)]+(['--test'] if test else []),cwd=exe.parent)
    for i in range(100):
        if p.poll()!=None:
            raise RuntimeError('quit %s'%p.returncode)
        if find(test):break
        time.sleep(.05)
    h=find(test)
    if not h:raise RuntimeError('no window')
    time.sleep(.35)
    print('started', h,p.pid,g.GetWindowRect(h),user.GetDpiForWindow(h))
    return h
def close(h):
    pid=win32process.GetWindowThreadProcessId(h)[1]
    g.PostMessage(h,k.WM_CLOSE,0,0)
    for i in range(100):
        if not g.IsWindow(h):break
        time.sleep(.04)
    time.sleep(.18)
    assert not g.IsWindow(h)
def capture(h,name):
    assert g.GetClassName(h).startswith('DTList.')
    time.sleep(.15)
    x,y,w,hgt=g.GetClientRect(h)
    dc=g.GetWindowDC(h)
    win=win32ui.CreateDCFromHandle(dc)
    mem=win.CreateCompatibleDC()
    bmp=win32ui.CreateBitmap()
    bmp.CreateCompatibleBitmap(win,w,hgt)
    mem.SelectObject(bmp)
    result=user.PrintWindow(h,mem.GetSafeHdc(),3)
    assert result
    img=Image.frombuffer('RGB',(w,hgt),bmp.GetBitmapBits(True),'raw','BGRX',0,1)
    img.save(str(root/'test'/(name+'.png')))
    g.DeleteObject(bmp.GetHandle());mem.DeleteDC();win.DeleteDC();g.ReleaseDC(h,dc)
    print(name,w,hgt)
def key(h,code):
    g.SendMessage(h,k.WM_KEYDOWN,code,0)
    g.SendMessage(h,k.WM_KEYUP,code,0)
def click(h,x,y,double=False):
    dpi=user.GetDpiForWindow(h)/96
    pt=a.MAKELONG(round(x*dpi),round(y*dpi))
    g.SendMessage(h,k.WM_MOUSEMOVE,0,pt)
    g.SendMessage(h,k.WM_LBUTTONDBLCLK if double else k.WM_LBUTTONDOWN,1,pt)
    g.SendMessage(h,k.WM_LBUTTONUP,0,pt)
    g.SendMessage(h,k.WM_MOUSELEAVE,0,0)
def edit(h,id=1):return g.GetDlgItem(h,id)
def setText(e,text):
    g.SendMessage(e,k.WM_SETTEXT,0,text)
def add(h,text):
    e=edit(h)
    setText(e,text)
    key(e,k.VK_RETURN)
    time.sleep(.035)
def alltext(e):
    buf=c.create_unicode_buffer(1200)
    user.SendMessageW(c.c_void_p(e),k.WM_GETTEXT,1200,buf)
    return buf.value
def snapshot():
    print((data/'tasks.tsv').read_text('utf-8-sig'))
if __name__=='__main__':
    h=find() or start()
    print('edit',g.GetWindowRect(edit(h)))
    capture(h,'initial')


def popup(h,slot,pt=None):
    x,y,rw,rh=g.GetClientRect(h)
    scale=user.GetDpiForWindow(h)/96
    if not pt:
        pt=(round(rw/scale)-31,29)
    p=a.MAKELONG(round(pt[0]*scale),round(pt[1]*scale))
    g.PostMessage(h,k.WM_LBUTTONDOWN,1,p);g.PostMessage(h,k.WM_LBUTTONUP,0,p)
    time.sleep(.14)
    for keycode in [k.VK_DOWN]*slot+[k.VK_RETURN]:
        g.PostMessage(h,k.WM_KEYDOWN,keycode,0)
        time.sleep(.035)
    time.sleep(.14)
def read():
    lines=(data/'tasks.tsv').read_text(encoding='utf-8-sig').splitlines()
    assert lines[0]=='DTList\t1'
    assert lines[-1]==f'END\t{len(lines)-2}'
    return [r.split('\t') for r in lines[1:-1]]
def usage(h,stage):
    pid=win32process.GetWindowThreadProcessId(h)[1]
    ph=a.OpenProcess(0x410,False,pid)
    mem=win32process.GetProcessMemoryInfo(ph)
    print('MEMORY',stage,'WS %.2f MiB private %.2f MiB'%(mem['WorkingSetSize']/1048576,mem['PagefileUsage']/1048576),'GDI',user.GetGuiResources(int(ph),0),'USER',user.GetGuiResources(int(ph),1))
    ph.Close()
def checkSize(h,w,hgt):
    p=user.GetDpiForWindow(h)/96
    b=g.GetWindowRect(h)
    print('geometry',b,w,hgt)
    assert abs((b[2]-b[0])/p-w)<1 and abs((b[3]-b[1])/p-hgt)<1
