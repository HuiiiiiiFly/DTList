from ui import *
def run():
    new_test()
    h=start();pid=win32process.GetWindowThreadProcessId(h)[1]
    add(h,'周末去公园散步 🌲')
    add(h,'备份工作文件')
    click(h,30,148);click(h,308,100)
    popup(h,9)
    def finddl():
        r=[]
        def handle(w,_):
            if g.GetClassName(w)=='#32770' and win32process.GetWindowThreadProcessId(w)[1]==pid and g.IsWindowVisible(w):r.append(w)
        g.EnumWindows(handle,None)
        return r[0] if r else 0
    for i in range(40):
        d=finddl()
        if d:break
        time.sleep(.1)
    assert d
    print('Save dialog',g.GetWindowText(d))
    try:
        assert '导出' in g.GetWindowText(d)
        dest=Path(root,'test','saved-'+str(time.time_ns())+'.txt')
        time.sleep(.18)
        controls=[]
        g.EnumChildWindows(d,lambda hw,_:controls.append((hw,g.GetClassName(hw),g.GetDlgCtrlID(hw),alltext(hw))) if g.GetClassName(hw)=='Edit' else None,None)
        print('input',controls)
        field=next(o[0] for o in controls if 'DT清单' in o[3])
        setText(field,str(dest))
        g.PostMessage(d,k.WM_COMMAND,k.IDOK,0)
        time.sleep(.68)
        assert dest.exists()
        text=dest.read_text(encoding='utf-8-sig')
        print(text)
        assert '[ ] ★ 周末去公园散步 🌲' in text and '[x] 备份工作文件' in text
        print('PASS: unicode export')
    finally:
        if g.IsWindow(d):g.PostMessage(d,k.WM_CLOSE,0,0);time.sleep(.3)
try:run()
finally:
    if find():
        g.PostMessage(find(),k.WM_CANCELMODE,0,0)
        time.sleep(.13)
        close(find())
