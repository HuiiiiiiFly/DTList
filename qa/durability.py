from ui import *
import shutil
from contextlib import contextmanager
from datetime import date,timedelta

def relocate(folder):
    parent=binary.parent.resolve()
    assert parent==(root/'test').resolve() and parent.parent==root.resolve()
    assert folder in [data,replica] and folder.resolve().parent==parent and not folder.is_symlink()
    dst=parent/('offline-'+folder.name+'-'+str(time.time_ns()))
    assert dst.resolve().parent==parent and not dst.exists()
    folder.rename(dst)

def content(folder):
    return [(folder/name).read_bytes() for name in ['tasks.tsv','appearance.ini']]

@contextmanager
def crash_run():
    assert not find() and binary.parent.resolve()==(root/'test').resolve()
    with subprocess.Popen([str(binary),'--test'],cwd=binary.parent) as p:
        try:
            for _ in range(80):
                if find():break
                time.sleep(.05)
            h=find()
            assert h and win32process.GetWindowThreadProcessId(h)[1]==p.pid
            time.sleep(.18)
            yield h
        finally:
            # Only this short-lived --test child. Do not send WM_CLOSE or save on exit.
            if p.poll() is None:p.kill()
            p.wait(timeout=4)
            time.sleep(.2)

def run():
    new_test()
    data.mkdir()
    yesterday=(date.today()-timedelta(days=1)).strftime('%Y%m%d')
    record=f'DTList\t1\r\n1\t{yesterday}\t0\t0\t0\t整理旅行照片\r\nEND\t1\r\n'.encode('utf-8-sig')
    ini=b'[Widget]\r\nWidth=340\r\nHeight=464\r\nX=0\r\nY=0\r\nDock=1\r\nTopmost=0\r\nTheme=1\r\nAccent=2195052\r\nFont=1\r\nFold=0\r\nCompact=0\r\n'
    (data/'tasks.tsv').write_bytes(record)
    (data/'appearance.ini').write_bytes(ini)
    with crash_run() as h:
        assert content(data)==content(replica)==[record,ini]
        capture(h,'blue-short')
        print('PASS: v1.1 settings and pending task from yesterday adopted without changes')
        click(h,309,100)
        add(h,'本次加入的中文任务')
        add(h,'已完成的任务')
        click(h,30,196)
        assert len(read())==3 and read()[0][3]=='1' and read()[2][2]!='0'
        popup(h,2)
        s=sub('外观与设置');assert s
        click(s,314,116)
        click(s,297,290)
        click(s,74,206)
        click(s,297,438)
        time.sleep(.18)
        state=content(data)
        assert state==content(replica) and b'Theme=7' in state[1] and b'Font=2' in state[1] and b'Width=286' in state[1]
    print('PASS: task, completion, star and settings committed before forced process exit')
    relocate(data)
    assert not data.exists() and replica.exists()
    h=start()
    assert content(data)==state==content(replica)
    checkSize(h,286,334)
    capture(h,'restored-directory')
    print('PASS: independent snapshot restored the whole primary directory after a forced exit')
    close(h)
    (data/'appearance.ini').write_bytes(b'[Widget]\r\nWidth=340\r\n')
    h=start()
    assert content(data)==state and any(data.glob('damaged-*.ini'))
    print('PASS: truncated preferences did not reset theme, geometry or font')
    close(h)
    relocate(replica)
    h=start()
    assert content(data)==content(replica)==state
    print('PASS: missing secondary directory recreated')
    relocate(data)
    add(h,'主目录消失以后再添加')
    assert len(read())==4 and (replica/'tasks.tsv').read_bytes()==(data/'tasks.tsv').read_bytes()
    close(h)
    assert content(data)==content(replica) and content(data)[1]==state[1]
    h=start()
    assert len(read())==4 and content(data)==content(replica)
    print('PASS: repaired missing directory during session, new changes and preferences survived')
    close(h)
    print('DURABILITY PASSED')
try:run()
finally:
    if find():
        g.PostMessage(find(),k.WM_CANCELMODE,0,0)
        time.sleep(.14)
        close(find())
