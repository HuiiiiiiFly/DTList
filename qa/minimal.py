from ui import *
from collections import Counter
def img(h,name):
    capture(h,name)
    return Image.open(root/'test'/(name+'.png')).convert("RGB")
def visibleCue(h,name,expected):
    e=edit(h)
    assert alltext(e)==''
    x,y,r,b=g.GetWindowRect(e);l,t=g.GetWindowRect(h)[:2]
    frame=img(h,name)
    x-=l;y-=t
    scale=user.GetDpiForWindow(h)/168
    bg=frame.getpixel((x+round(158*scale),y+10))
    pix=sum(1 for i in range(x+5,x+round(137*scale)) for j in range(y+2,b-t-2) if frame.getpixel((i,j))!=bg)
    print('input text pixels',pix,'expected',expected)
    assert (pix>55 if expected else pix==0)
def focus_input(h):
    e=edit(h)
    p=a.MAKELONG(29,16)
    g.PostMessage(e,k.WM_LBUTTONDOWN,1,p)
    g.PostMessage(e,k.WM_LBUTTONUP,0,p)
    time.sleep(.04)
def sample(frame,x,y):
    return frame.getpixel((round(x*frame.width/595),round(y*frame.height/812)))
def sameBackground(frame):
    bg=(32,36,46)
    assert sample(frame,45,225)==bg
    colors=Counter(sample(frame,x,y) for x in range(335,510,2) for y in range(10,119,2))
    assert list(colors)==[bg],colors.most_common(5)
def run():
    assert binary.parent.name=='test' and data.name=='test-data'
    new_test()
    h=start()
    visibleCue(h,'cue-blank',True)
    focus_input(h)
    visibleCue(h,'cue-active',False)
    click(h,125,246)
    visibleCue(h,'cue-blur',True)
    popup(h,2)
    s=sub('外观与设置');assert s
    click(s,313,116)
    assert 'Theme=7' in (data/'appearance.ini').read_text()
    capture(s,'minimal-settings')
    f=img(h,'minimal-empty')
    sameBackground(f)
    assert all(sample(f,x,y)==(32,36,46) for x in range(146,453,2) for y in range(266,395,2))
    click(s,293,437)
    time.sleep(.12)
    focus_input(h)
    visibleCue(h,'minimal-focus',False)
    for t in ('整理本周实验记录','完成课程设计图纸','去图书馆还书','晚上跑步 3 公里','给绿植浇水'):
        add(h,t)
    visibleCue(h,'minimal-after-add',False)
    click(h,309,100);click(h,30,292);click(h,7,350)
    visibleCue(h,'minimal',True)
    assert len(read())==5
    close(h);h=start()
    restored=img(h,'minimal-restored')
    assert all(sample(restored,x,y)==(32,36,46) for x in range(337,500,3) for y in range(10,119,2))
    popup(h,1)
    m=sub('完整清单');assert m
    focus_input(m)
    visibleCue(m,'full-input-focus',False)
    click(m,6,361)
    visibleCue(m,'full-input-blur',True)
    g.SendMessage(m,k.WM_CLOSE,0,0)
    popup(h,2)
    s=sub('外观与设置');assert s
    click(s,223,116)
    assert 'Theme=5' in (data/'appearance.ini').read_text()
    back=img(h,'night-back')
    assert len(set(sample(back,x,y) for x in range(337,500,3) for y in range(10,119,2)))>10
    assert len(read())==5
    print('PASS: prompt hides on focus and after Enter, reappears on blur, minimal mode, restart and return to night')
    close(h)
try:run()
finally:
    if find():
        g.PostMessage(find(),k.WM_CANCELMODE,0,0)
        time.sleep(.13)
        close(find())
