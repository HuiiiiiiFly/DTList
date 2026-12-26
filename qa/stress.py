from ui import *
import traceback
def run():
    new_test()
    h=start()
    usage(h,'cold')
    e=edit(h)
    for i in range(10):add(h,f'日程 · No.{i+1}')
    usage(h,'ten')
    for group in range(3):
        for i in range(80):
            click(h,309,100)
            if i%10==0:g.SendMessage(h,k.WM_PAINT,0,0)
        time.sleep(.2)
        usage(h,'toggle-'+str((group+1)*80))
    popup(h,2)
    s=sub('外观与设置');assert s
    usage(h,'style panel')
    for j in range(4):
        for i in range(9):
            click(s,38+(i%6)*37,116)
            click(s,75+110*(i%3),292)
        usage(h,'style changes-'+str(18*(j+1)))
    click(s,60,438);click(s,294,437)
    time.sleep(.2)
    usage(h,'style closed')
    for i in range(5):
        popup(h,1)
        m=sub('完整清单')
        assert m
        q=edit(m,2)
        setText(q,'日程 · No.3')
        time.sleep(.03)
        g.SendMessage(m,k.WM_CLOSE,0,0)
        time.sleep(.09)
        usage(h,'manager round '+str(i+1))
    # verify the adjusted position is restored after re-launch
    popup(h,4)
    assert 'Dock=0' in (data/'appearance.ini').read_text()
    g.SetWindowPos(h,0,86,122,605,799,k.SWP_NOACTIVATE|k.SWP_NOZORDER)
    g.SendMessage(h,k.WM_EXITSIZEMOVE,0,0)
    close(h)
    h=start()
    rc=g.GetWindowRect(h)
    assert abs(rc[0]-86)<2 and abs(rc[1]-122)<2 and abs(rc[2]-rc[0]-605)<2
    print('PASS: move/resize persisted')
    popup(h,3)
    assert 'Dock=1' in (data/'appearance.ini').read_text()
    rc=g.GetWindowRect(h)
    wa=a.GetMonitorInfo(a.MonitorFromWindow(h))['Work']
    assert abs((wa[2]-rc[2])-19*user.GetDpiForWindow(h)/96)<=1 and wa[2]-rc[2]==rc[1]-wa[1]
    print('PASS: anchor again')
    # Run a second copy in the same test session.
    result=subprocess.run([str(binary),'--test'],timeout=4)
    assert result.returncode==0 and find()==h
    print('PASS: single instance')
    usage(h,'ten tasks reopened')
    close(h)
    print('STRESS PASSED')
try:
    run()
finally:
    if find():
        g.PostMessage(find(),k.WM_CANCELMODE,0,0)
        time.sleep(.13)
        close(find())
