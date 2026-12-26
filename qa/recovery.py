from ui import *
import threading,win32file
def waitwin(cls,pid,seconds=6):
    deadline=time.time()+seconds
    while time.time()<deadline:
        ans=[]
        def check(h,_):
            if g.GetClassName(h)==cls and win32process.GetWindowThreadProcessId(h)[1]==pid:ans.append(h)
        g.EnumWindows(check,None)
        if ans and g.IsWindowVisible(ans[0]):return ans[0]
        time.sleep(.06)
    raise TimeoutError(cls)
def ownerpid(h):return win32process.GetWindowThreadProcessId(h)[1]
def dialogtext(d):
    r=[]
    g.EnumChildWindows(d,lambda h,_:r.append(g.GetWindowText(h)) if g.GetClassName(h)=='Static' else None,None)
    return ''.join(r)
def run():
    new_test()
    assert data.name=='test-data'
    h=start()
    add(h,'要保留的待办')
    add(h,'以前完成的任务')
    click(h,30,148)
    assert read()[1][2]!='0'
    close(h)
    focus=data/'tasks.tsv'
    raw=focus.read_text(encoding='utf-8')
    raw=raw.replace('\t'+read()[1][2]+'\t0\t'+read()[1][4],'\t20260102\t0\t'+read()[1][4])
    focus.write_text(raw,encoding='utf-8')
    h=start()
    capture(h,'rollover')
    popup(h,1)
    m=sub('完整清单');assert m
    click(m,435,130)
    click(m,102,224,True)
    assert alltext(edit(m))=='以前完成的任务'
    key(edit(m),k.VK_ESCAPE)
    capture(m,'history')
    g.SendMessage(m,k.WM_CLOSE,0,0)
    print('PASS: older completed stays in manager only')
    add(h,'上一次修改')
    assert len(read())==3
    previous=focus.read_bytes()
    add(h,'最新的一笔')
    assert (data/'tasks.bak').read_bytes()==previous
    print('PASS: last valid version retained')
    # Simulate a sharing violation on the temp file. Draft must survive.
    file=win32file.CreateFile(str(data/'tasks.tmp'),0x40000000,0,None,2,0,None)
    before=focus.read_bytes()
    e=edit(h)
    setText(e,'磁盘写入失败后保留')
    g.PostMessage(e,k.WM_KEYDOWN,k.VK_RETURN,0)
    d=waitwin('#32770',ownerpid(h))
    print('write warning:',dialogtext(d))
    assert '未能写入' in dialogtext(d)
    time.sleep(.15);g.PostMessage(d,k.WM_CLOSE,0,0);time.sleep(.22)
    assert focus.read_bytes()==before and alltext(e)=='磁盘写入失败后保留'
    file.Close()
    print('PASS: disk error rolls back, draft stays')
    close(h)
    damaged=b'truncated'
    focus.write_bytes(damaged)
    h=start()
    assert focus.read_bytes()==before and len(read())==4
    print('PASS: new independent copy restores the latest change')
    close(h)
    # Simultaneous damage to both current files still permits previous-version recovery.
    focus.write_bytes(damaged)
    (replica/'tasks.tsv').write_bytes(damaged)
    p=subprocess.Popen([str(binary),'--test'],cwd=binary.parent)
    d=waitwin('#32770',p.pid);print('warning:',dialogtext(d))
    assert '恢复清单' in dialogtext(d)
    time.sleep(.15);g.PostMessage(d,k.WM_CLOSE,0,0)
    h=waitwin('DTList.Preview.1',p.pid)
    time.sleep(.16)
    assert focus.read_bytes()==previous and len(read())==3
    assert any(x.read_bytes()==damaged for x in data.glob('damaged-*.tsv'))
    print('PASS: valid previous version recovered, damaged original preserved')
    capture(h,'recovered')
    close(h)
    print('RECOVERY PASSED')
try:run()
finally:
    if find():
        g.PostMessage(find(),k.WM_CANCELMODE,0,0)
        time.sleep(.13)
        close(find())
