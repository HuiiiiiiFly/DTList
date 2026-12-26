from ui import *
import configparser, traceback
# Always run this script on the isolated desktop via isolate.py.
assert binary.parent.name=='test' and data.name=='test-data'
def run():
    new_test()
    h=start()
    usage(h,'initial')
    checkSize(h,340,464)
    dpi=user.GetDpiForWindow(h)
    wa=a.GetMonitorInfo(a.MonitorFromWindow(h))['Work'];b=g.GetWindowRect(h)
    assert abs((wa[2]-b[2])-19*dpi/96)<=1 and wa[2]-b[2]==b[1]-wa[1]
    capture(h,'empty')
    e=edit(h)
    add(h,'   ')
    assert not (data/'tasks.tsv').exists()
    setText(e,'尚未上屏')
    g.SendMessage(e,k.WM_IME_STARTCOMPOSITION,0,0)
    key(e,k.VK_RETURN)
    assert not (data/'tasks.tsv').exists()
    g.SendMessage(e,k.WM_IME_ENDCOMPOSITION,0,0)
    lines=['整理本周实验记录','完成课程设计图纸','去图书馆还书','晚上跑步 3 公里','给绿植浇水']
    for t in lines:add(h,' '+t+'  ')
    assert [t[-1] for t in read()]==lines
    print('PASS: blank ignored, IME composition ignored, trim and add by Enter')
    click(h,309,100);click(h,30,292)
    assert read()[0][3]=='1' and int(read()[4][2])>0
    click(h,7,350)
    capture(h,'five')
    usage(h,'five')
    click(h,30,330)
    assert read()[4][2]=='0'
    click(h,30,292)
    assert read()[4][2]!='0'
    print('PASS: star, toggle, restore')
    setText(e,'先保留这段草稿')
    click(h,130,147,True)
    assert alltext(e)==lines[1]
    setText(e,'临时内容')
    key(e,k.VK_ESCAPE)
    assert alltext(e)=='先保留这段草稿' and read()[1][-1]==lines[1]
    click(h,145,147,True)
    setText(e,lines[1]+' ✓')
    key(e,k.VK_RETURN)
    assert alltext(e)=='先保留这段草稿' and read()[1][-1]==lines[1]+' ✓'
    setText(e,'')
    click(h,100,148)
    key(h,k.VK_DELETE)
    assert len(read())==4
    capture(h,'undo')
    click(h,226,373)
    assert len(read())==5 and read()[1][-1]==lines[1]+' ✓'
    print('PASS: edit, Esc, draft restoration, delete and undo')
    click(h,137,148,True)
    setText(e,lines[1])
    key(e,k.VK_RETURN)
    popup(h,2)
    s=sub('外观与设置');assert s
    capture(s,'settings')
    for i in [1,2,3,4,5]:
        click(s,38+37*i,116)
        time.sleep(.05)
    capture(h,'night')
    capture(s,'night-settings')
    click(s,75,205)
    click(s,291,289)
    checkSize(h,286,334)
    capture(h,'small')
    click(s,321,351)
    assert g.GetWindowLong(h,k.GWL_EXSTYLE)&k.WS_EX_TOPMOST
    click(s,321,351)
    assert not (g.GetWindowLong(h,k.GWL_EXSTYLE)&k.WS_EX_TOPMOST)
    click(s,296,437)
    time.sleep(.08)
    assert not sub('外观与设置')
    close(h)
    h=start()
    checkSize(h,286,334)
    ini=(data/'appearance.ini').read_text()
    assert 'Theme=5' in ini and 'Font=2' in ini
    assert len(read())==5
    print('PASS: style, font, size, always on top, persistence after process restart')
    popup(h,2)
    s=sub('外观与设置');assert s
    click(s,60,438);click(s,294,437)
    checkSize(h,340,464)
    popup(h,1)
    m=sub('完整清单');assert m
    capture(m,'manager')
    q=edit(m,2)
    setText(q,'图纸')
    capture(m,'filtered')
    click(m,110,185,True)
    assert alltext(edit(m))==lines[1]
    key(edit(m),k.VK_ESCAPE)
    setText(q,'')
    click(m,421,129)
    click(m,100,222,True)
    assert alltext(edit(m))==lines[4]
    key(edit(m),k.VK_ESCAPE)
    click(m,297,129)
    click(m,100,185,True)
    assert alltext(edit(m))==lines[0]
    key(edit(m),k.VK_ESCAPE)
    usage(h,'manager')
    print('PASS: full window, search and history filters')
    close(m)
    click(h,120,29,True)
    checkSize(h,340,72)
    capture(h,'compact')
    click(h,306,58)
    checkSize(h,340,464)
    print('PASS: collapse and expand')
    setText(edit(h),'阅读资料，整理核心结论和需要重复验证的数据。与同学核对下周安排。📚')
    click(h,300,427)
    assert read()[-1][-1].endswith('📚')
    capture(h,'long')
    for i in range(15):add(h,'计划条目 %d'%(i+1))
    assert len(read())==21
    capture(h,'scrolled')
    usage(h,'21 items')
    for _ in range(14):g.SendMessage(h,k.WM_MOUSEWHEEL,a.MAKELONG(0,120),0)
    click(h,112,100,True)
    assert alltext(edit(h))==lines[0]
    key(edit(h),k.VK_ESCAPE)
    print('PASS: click-to-add, emoji, long Chinese text, scrolling')
    close(h)
    h=start(); assert len(read())==21
    print('PASS: all tasks loaded')
    close(h)
    print('ALL PASSED')
try:
    run()
finally:
    if find():
        g.PostMessage(find(),k.WM_CANCELMODE,0,0)
        time.sleep(.13)
        close(find())
