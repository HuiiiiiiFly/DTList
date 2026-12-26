#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0a00
#define WINVER 0x0a00
#define _WIN32_IE 0x0a00
#define STRSAFE_NO_DEPRECATE
#include <windows.h>
#include <windowsx.h>
#include <objbase.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <imm.h>
#include <gdiplus.h>
#include "store.h"
#include "art.h"

static constexpr wchar_t ClassWidget[]=L"DTList.Widget.1";
static constexpr wchar_t ClassTest[]=L"DTList.Preview.1";
static constexpr wchar_t ClassPanel[]=L"DTList.Panel.1";
static constexpr UINT WM_TRAY=WM_APP+2, WM_WAKEUP=WM_APP+3;
static constexpr UINT TIMER_DATE=11,TIMER_NOTICE=12,TIMER_DESKTOP=13;
static constexpr int Widget=0,Manager=1,Settings=2;
static constexpr int SizeW[]={286,340,414}, SizeH[]={334,464,570};
static constexpr int SettingsW=368,SettingsH=472,WidgetHeader=72;
static HINSTANCE app;
static HICON appIcon,smallIcon;
static UINT taskbarCreated;
static SYSTEMTIME dateNow;
static bool quitting=false;
static NOTIFYICONDATAW tray;
static HBRUSH fieldBrush;
static bool autoLaunch;
enum Kind {Nothing, More, Close, Header, ExpandSmall, Add, Submit, ItemText, Check, Star, Group, Scroll, Track, Notice,
           Filter, ClearFilter, SearchBox, Theme, AppSize, TextSize, TopSwitch, BootSwitch, Defaults, Done};
struct Target {
    Kind k;int id;
    bool operator==(Target other) const {return k==other.k&&id==other.id;}
    bool operator!=(Target other) const {return !(*this==other);}
};
struct Row {int id,day,y,h,textHeight;};
struct View {
    HWND hwnd,input,search;
    int mode,dpi,w,h,top,bottom,scroll,total,waiting,finished,stars,tab;
    int editing,selected,dragY,startOff,ime,toast;
    bool initial,tracking,adjust;
    Target hover,down;
    Fonts fonts;
    Array<Row> rows;
    wchar_t saved[MaxText+1],query[130];
    bool mini() const {return mode==Widget;}
    bool compact() const {return mini()&&prefs.compact;}
    int toPx(int x)const {return px(x,dpi);}
    int dip(int x)const {return units(x,dpi);}
    int maxScroll()const{return high(0,total-bottom+top);}
    Box inputBox()const{return {15,h-60,w-30,46};}
    Box searchBox()const{return {21,63,w-42,38};}
    Box thumb() const {
        int vh=bottom-top-8;
        int sh=clamp(vh*vh/high(1,total),27,vh);
        int y=top+4+MulDiv(scroll,vh-sh,high(1,maxScroll()));
        return {w-8,y,4,sh};
    }
    void invalidate(){if(hwnd)InvalidateRect(hwnd,nullptr,FALSE);}
    void resetHover(){hover={};down={};}
    void reflow();
    void layout();
    void ensure(int id);
    void paint(HDC dc);
    void drawHeader(Art& a);
    void drawList(Art& a);
    void drawInput(Art& a);
    void drawSettings(Art& a);
    Target hit(int x,int y);
    void act(Target target);
    void handleKey(int key,bool ctrl,bool shift);
    void refreshFonts();
};
static View widget,manager,settings;
static void placeWidget(bool active=false);
static void showManager(bool search=false);
static void showSettings();
static void mainMenu(View& v,POINT pt);
static void itemMenu(View& v,int id,POINT pt);
static void setEdit(View& v,int id);
static void submit(View& v);
static void dateRefresh();
static void updateTray();
static void resetStyle();
static void undo(View& v);

static int byRecent(const void* a,const void* b) {
    Task* x=*(Task*const*)a;Task* y=*(Task*const*)b;
    if(x->day!=y->day)return y->day-x->day;
    return x->stamp==y->stamp?y->id-x->id:x->stamp>y->stamp?-1:1;
}
static bool containsText(const wchar_t* s,const wchar_t* q){
    return !*q || FindStringOrdinal(FIND_FROMSTART,s,-1,q,-1,TRUE)>=0;
}
void View::refreshFonts(){
    fonts.create(dpi);
    if(input)SendMessageW(input,WM_SETFONT,(WPARAM)fonts.body,TRUE);
    if(search)SendMessageW(search,WM_SETFONT,(WPARAM)fonts.medium,TRUE);
}
void View::reflow(){
    if(mode==Settings||!hwnd)return;
    rows.n=0;total=4;waiting=finished=stars=0;
    Array<Task*> done={};
    for(int i=0;i<tasks.n;++i){
        auto t=tasks[i];
        if(t->day){
            if(!mini()||t->day==today) {
                finished++;
                if((mini()&&!prefs.fold)||(!mini()&&(tab==0||tab==3)&&containsText(t->text,query)))done.add(t);
            }
        }else{waiting++;stars+=t->star;}
    }
    if(compact()){done.dispose();invalidate();return;}
    HDC dc=GetDC(hwnd);auto old=SelectObject(dc,fonts.body);
    TEXTMETRICW metrics={};GetTextMetricsW(dc,&metrics);
    auto addRow=[&](Task* t){
        RECT b={0,0,toPx(w-98),0};
        int height=DrawTextW(dc,t->text,-1,&b,DT_CALCRECT|DT_WORDBREAK|DT_EDITCONTROL|DT_NOPREFIX);
        height=low(high(height,metrics.tmHeight),metrics.tmHeight*(mini()?3:50));
        int textH=(int)((height*96LL+dpi-1)/dpi);
        int rh=high(48,textH+20);
        rows.add({t->id,t->day,total,rh,textH});total+=rh;
    };
    if(mini()||tab!=3) {
        for(int star=1;star>=0;star--){
            if(!star &&tab==2)break;
            for(int i=0;i<tasks.n;i++){
                Task* t=tasks[i]; if(t->star!=star||t->day)continue;
                if(!mini()&&!containsText(t->text,query))continue;
                addRow(t);
            }
        }
    }
    if(mini()&&finished){rows.add({0,today,total,38,0});total+=38;}
    if(done.n>1)qsort(done.data,done.n,sizeof(Task*),byRecent);
    int lastDay=-1;
    for(int i=0;i<done.n;i++) {
        if(!mini() && done[i]->day!=lastDay){
            lastDay=done[i]->day;rows.add({0,lastDay,total,37,0});total+=37;
        }
        addRow(done[i]);
    }
    total+=6;done.dispose();
    SelectObject(dc,old);ReleaseDC(hwnd,dc);
    scroll=clamp(scroll,0,maxScroll());
    if(selected&&!task(selected))selected=0;
    invalidate();
}
void View::layout(){
    if(!hwnd)return;
    RECT rc;GetClientRect(hwnd,&rc);w=dip(rc.right);h=dip(rc.bottom);
    if(mode==Settings){invalidate();return;}
    top=mini()?WidgetHeader:157;
    bottom=h-70;
    auto placeEdit=[&](HWND e,Box field,int left,int right,HFONT f){
        if(!e)return;
        if(compact()){ShowWindow(e,SW_HIDE);return;}
        HDC dc=GetDC(e);HGDIOBJ old=SelectObject(dc,f);TEXTMETRICW tm;
        GetTextMetricsW(dc,&tm);SelectObject(dc,old);ReleaseDC(e,dc);
        int y=toPx(field.y)+(toPx(field.h)-tm.tmHeight)/2;
        int x=toPx(field.x+left);
        SetWindowPos(e,nullptr,x,y,toPx(field.x+field.w-right)-x,tm.tmHeight+1,SWP_NOZORDER|SWP_NOACTIVATE|SWP_SHOWWINDOW);
        SendMessageW(e,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(0,0));
    };
    placeEdit(input,inputBox(),39,48,fonts.body);
    placeEdit(search,searchBox(),37,36,fonts.medium);
    reflow();
}
void View::ensure(int id){
    for(int i=0;i<rows.n;i++)if(rows[i].id==id){
        auto r=rows[i];
        if(scroll+bottom-top<r.y+r.h)scroll=r.y+r.h-bottom+top+2;
        if(scroll>r.y)scroll=high(0,r.y-3);
        scroll=clamp(scroll,0,maxScroll());break;
    }
    invalidate();
}
static void menuButton(Art& a,int x,int y,bool hot,bool frosted){
    if(frosted||hot) a.disk(x,y,15,hot?pal.light:pal.bg,hot?245:190);
    a.dots(x,y,pal.fg);
}
void View::drawHeader(Art& a){
    if(mini()){
        if(prefs.theme!=MinimalTheme)scenery(a,w,top,!compact());
        wchar_t date[32],day[8],s[64];
        StringCchPrintfW(date,32,L"%d月%d日",dateNow.wMonth,dateNow.wDay);
        StringCchPrintfW(day,8,L"周%c",L"日一二三四五六"[dateNow.wDayOfWeek%7]);
        int cy=23;
        int dw=a.measure(fonts.date,date);
        a.text({21,cy-19,dw+4,38},fonts.date,pal.fg,date);
        a.text({21+dw+10,cy-12,48,29},fonts.day,pal.accent,day);
        menuButton(a,w-31,24,hover.k==More,true);
        int sy=53;
        a.progress(29,sy,finished,waiting+finished);
        if(!finished&&!waiting)StringCchCopyW(s,64,L"今日待办  0");
        else if(!waiting)StringCchPrintfW(s,64,L"今日已完成  %d 项",finished);
        else StringCchPrintfW(s,64,L"待办 %d   ·   已完成 %d",waiting,finished);
        a.text({44,sy-12,w-54,24},fonts.sub,mix(pal.fg,pal.bg,23),s);
        if(compact()){
            int x=w-31,y=53;
            a.line(x-4,y-2,x,y+2,pal.muted,1.5f);a.line(x,y+2,x+4,y-2,pal.muted,1.5f);
        }
    }else{
        a.disk(33,33,12,pal.accent);a.check(33,33,1.25f,pal.accentInk);
        a.text({54,12,w-158,41},fonts.title,pal.fg,L"DT清单");
        menuButton(a,w-69,32,hover.k==More,false);
        if(hover.k==Close)a.disk(w-29,32,15,pal.hover);
        a.close(w-29,32,pal.fg,5);
        Box b=searchBox();a.round(b.x,b.y,b.w,b.h,11,pal.field);
        if(GetFocus()==search)a.frame(b.x+.5f,b.y+.5f,b.w-1,b.h-1,11,mix(pal.bg,pal.accent,55));
        a.circle(40,81,5.7f,pal.muted,1.55f);a.line(44,85,48,89,pal.muted,1.5f);
        if(*query)a.close(w-40,82,pal.muted,4);
        wchar_t captions[4][40];int counts[]={waiting+finished,waiting,stars,finished};
        const wchar_t* titles[]={L"全部",L"待办",L"重要",L"已完成"};
        for(int i=0;i<4;i++){
            StringCchPrintfW(captions[i],40,L"%s  %d",titles[i],counts[i]);
            int x=16+(w-32)*i/4,bw=(w-32)/4;
            bool active=tab==i;
            if(hover.k==Filter && hover.id==i)a.round(x+3,111,bw-6,34,8,pal.hover);
            a.text({x,108,bw,41},active?fonts.day:fonts.medium,active?pal.accent:pal.muted,captions[i],DT_CENTER);
            if(active)a.round(x+bw/2-14,153,28,3,1.5f,pal.accent);
        }
        a.line(0,156,w,156,pal.line,.7f);
    }
}

void View::drawList(Art& a){
    int available=bottom-top;
    bool all=mini()&&!waiting && finished&&prefs.fold;
    if(!rows.n||all) {
        if(all)available-=42;
        int y=bottom-available/2;
        const wchar_t* msg=mini()?L"今天想做点什么？":*query?L"没有匹配的任务":tab==2?L"还没有标记重要的待办":tab==3?L"还没有完成记录":L"这里还没有任务";
        if(all)msg=L"今天的计划都完成了";
        if(prefs.theme!=MinimalTheme&&available>134){emptyArt(a,w/2.f,y-21.f,all);y+=32;}
        if(available>48)a.text({9,y-14,w-18,28},fonts.medium,pal.muted,msg,DT_CENTER);
        if(!all)return;
    }
    for(int i=0;i<rows.n;i++){
        auto r=rows[i];int y=top+r.y-scroll;
        if(y+r.h<=top+15)continue;
        if(y>=bottom-15)break;
        int mid=y+r.h/2;
        if(!r.id) {
            wchar_t s[64];
            if(mini()) {
                int x=28;
                if(prefs.fold){a.line(x-1,mid-4,x+3,mid,pal.muted,1.6f);a.line(x+3,mid,x-1,mid+4,pal.muted,1.6f);}
                else{a.line(x-4,mid-2,x,mid+2,pal.muted,1.6f);a.line(x,mid+2,x+4,mid-2,pal.muted,1.6f);}
                StringCchPrintfW(s,64,L"已完成  %d",finished);
            } else {
                if(r.day==today)StringCchCopyW(s,64,L"今天完成");
                else StringCchPrintfW(s,64,L"%d 年 %d 月 %d 日",r.day/10000,r.day/100%100,r.day%100);
            }
            int offset=mini()?44:22;
            int textW=a.measure(fonts.sub,s);
            a.text({offset,y,textW+6,r.h},fonts.sub,mini()&&hover.k==Group?pal.accent:pal.muted,s);
            a.line(offset+textW+12,mid,w-23,mid,pal.line,.8f);
            continue;
        }
        auto t=task(r.id);if(!t)continue;
        bool hot=hover.id==r.id&&(hover.k==ItemText||hover.k==Check||hover.k==Star);
        bool chosen=selected==t->id&&GetFocus()==hwnd;
        if(hot||chosen||editing==r.id)
            a.round(11,y+2,w-22,r.h-4,11,editing==r.id||chosen?pal.light:pal.hover);
        if(!t->day) {
            if(hot&&hover.k==Check)a.disk(30,mid,12,pal.light);
            a.circle(30,mid,8.35f,hot&&hover.k==Check?pal.accent:mix(pal.bg,pal.accent,46),1.55f);
        } else {
            a.disk(30,mid,9,pal.accent);a.check(30,mid,1.02f,pal.accentInk);
        }
        a.text({50,y+(r.h-r.textHeight)/2,w-98,r.textHeight+1},
            t->day?fonts.deleted:fonts.body,t->day?pal.muted:pal.fg,t->text,DT_LEFT,true);
        if(!t->day&&(hot||t->star||chosen)){
            a.star(w-31,mid,t->star,t->star||hover.k==Star?pal.gold:pal.quiet);
        }
        if(!hot&&!chosen&&i+1<rows.n&&rows[i+1].id)a.line(50,y+r.h,w-21,y+r.h,pal.line,.65f);
    }
    if(maxScroll()){
        Box sb=thumb();a.round(sb.x,sb.y,sb.w,sb.h,2,pal.muted,hover.k==Scroll||down.k==Scroll?160:78);
    }
}
void View::drawInput(Art& a){
    Box b=inputBox();
    bool focus=GetFocus()==input;
    a.round(b.x,b.y,b.w,b.h,14,pal.field);
    if(focus||editing)a.frame(b.x+.5f,b.y+.5f,b.w-1,b.h-1,14,mix(pal.bg,pal.accent,56),1.15f);
    int x=b.x+21,y=b.y+23;
    if(editing) {
        a.disk(x,y,10,pal.light);a.close(x,y,pal.accent,3.6f);
    }else if(prefs.theme==MinimalTheme){
        a.line(x-6,y,x+6,y,pal.accent,1.7f);a.line(x,y-6,x,y+6,pal.accent,1.7f);
    }else{
        a.sparkle(x-1,y+1,8.7f,pal.accent);a.sparkle(x+6,y-6,3.3f,pal.accent);
    }
    x=b.x+b.w-23;
    bool ready=GetWindowTextLengthW(input)>0;
    Ink btn=hover.k==Submit?mix(pal.accent,pal.fg,16):ready?pal.accent:mix(pal.bg,pal.accent,pal.dark?85:75);
    a.round(x-15,y-15,30,30,10,btn);
    if(editing)a.check(x,y,1.32f,pal.accentInk);
    else{
        a.line(x,y+6,x,y-6,pal.accentInk,1.9f);
        a.line(x-5.3f,y-.6f,x,y-6,pal.accentInk,1.9f);a.line(x+5.3f,y-.6f,x,y-6,pal.accentInk,1.9f);
    }
    if(toast&&undoChange.id){
        int left=w/2-82,y0=bottom-38;
        a.round(left,y0,164,34,11,pal.fg,246);
        a.text({left+14,y0,92,34},fonts.sub,pal.bg,L"已删除任务");
        a.text({left+103,y0,49,34},fonts.button,pal.dark?0x17795e:0x9de9d9,L"撤销",DT_CENTER);
    }
}
static Box choiceBox(int index,int y) {return {22+index*110,y,104,39};}
static constexpr int themeX(int i){return 38+37*i;}
static constexpr Box minimalBox={281,100,64,32};
void View::drawSettings(Art& a){
    a.text({22,12,w-78,40},fonts.title,pal.fg,L"外观与设置");
    if(hover.k==Close)a.disk(w-29,32,15,pal.hover);
    a.close(w-29,32,pal.fg,5);
    a.text({23,63,180,28},fonts.day,pal.fg,L"主题颜色");
    a.text({w-130,63,106,28},fonts.sub,pal.muted,labels[prefs.theme],DT_RIGHT);
    for(int i=0;i<=CustomTheme;i++) {
        int x=themeX(i),y=116;
        Ink c=i==CustomTheme?(Ink)prefs.custom:(i==NightTheme?0x282f43:themes[i]);
        if(prefs.theme==i||hover==Target{Theme,i})a.circle(x,y,17,prefs.theme==i?pal.accent:pal.quiet,1.6f);
        if(i==NightTheme&&pal.dark)a.circle(x,y,14.5f,pal.quiet,1);
        if(i==CustomTheme&&prefs.theme!=CustomTheme){
            for(int k=0;k<5;k++) {
                SolidBrush b(color(themes[k]));a.g.FillPie(&b,x-14,y-14,28,28,k*72.f-90,73.f);
            }
            a.disk(x,y,7,pal.bg);a.line(x-3,y,x+3,y,pal.fg,1.35f);a.line(x,y-3,x,y+3,pal.fg,1.35f);
        }else{
            a.disk(x,y,14,c);
            if(prefs.theme==i)a.check(x,y,1.2f,luminance(c)>170?0x202430:0xffffff);
            else if(i==NightTheme){a.disk(x,y,7,0xffe3ad);a.disk(x+3,y-3,6.5f,c);}
        }
    }
    const Box mb=minimalBox;
    bool minimal=prefs.theme==MinimalTheme;
    bool hovered=hover==Target{Theme,MinimalTheme};
    a.round(mb.x,mb.y,mb.w,mb.h,11,hovered?0x343c4a:0x20242e);
    if(minimal||hovered||pal.dark)
        a.frame(mb.x+.5f,mb.y+.5f,mb.w-1,mb.h-1,11,minimal?pal.accent:pal.quiet,minimal?1.5f:1.f);
    a.text(mb,fonts.button,minimal?pal.accent:0xf1f5f8,labels[MinimalTheme],DT_CENTER);
    a.text({23,153,170,25},fonts.day,pal.fg,L"组件大小");
    wchar_t value[40];StringCchPrintfW(value,40,L"%d × %d",prefs.w,prefs.h);
    a.text({190,153,154,25},fonts.sub,pal.muted,value,DT_RIGHT);
    a.text({23,238,170,25},fonts.day,pal.fg,L"清单字号");
    const wchar_t* sz[]={L"紧凑",L"标准",L"宽松"};
    const wchar_t* fs[]={L"小号",L"中号",L"大号"};
    for(int i=0;i<3;i++)for(int f=0;f<2;f++){
        Box b=choiceBox(i,f?271:186);
        bool sel=f?prefs.font==i:prefs.w==SizeW[i]&&prefs.h==SizeH[i];
        bool hot=hover==Target{f?TextSize:AppSize,i};
        a.round(b.x,b.y,b.w,b.h,10,sel?pal.light:hot?pal.hover:pal.field);
        if(sel||hot)a.frame(b.x+.5f,b.y+.5f,b.w-1,b.h-1,10,sel?pal.accent:pal.edge);
        a.text(b,sel?fonts.button:fonts.medium,sel?pal.accent:pal.muted,f?fs[i]:sz[i],DT_CENTER);
    }
    a.line(23,328,w-23,328,pal.line,.85f);
    for(int i=0;i<2;i++){
        int y=352+i*40;
        a.text({23,y-18,220,36},fonts.medium,pal.fg,i?L"开机自启动（登录后）":L"组件始终置顶");
        bool on=i?autoLaunch:prefs.top;
        a.round(w-63,y-11,40,22,11,on?pal.accent:pal.quiet);
        a.disk(on?w-34:w-52,y,8.2f,on?pal.accentInk:0xffffff);
    }
    a.text({23,421,140,36},fonts.sub,hover.k==Defaults?pal.accent:pal.muted,L"恢复默认外观");
    a.round(w-116,420,93,36,11,hover.k==Done?mix(pal.accent,pal.fg,12):pal.accent);
    a.text({w-116,420,93,36},fonts.button,pal.accentInk,L"完成",DT_CENTER);
}
void View::paint(HDC dc){
    RECT rc;GetClientRect(hwnd,&rc);if(!rc.right||!rc.bottom)return;
    HDC mem=CreateCompatibleDC(dc);
    HBITMAP bitmap=CreateCompatibleBitmap(dc,rc.right,rc.bottom);
    if(!mem||!bitmap){if(mem)DeleteDC(mem);if(bitmap)DeleteObject(bitmap);return;}
    HGDIOBJ old=SelectObject(mem,bitmap);
    {
        Art a(mem,dpi);a.g.Clear(color(pal.bg));
        if(mode==Settings)drawSettings(a);
        else {
            drawHeader(a);
            if(!compact()&&!toast)drawInput(a);
        }
    }
    if(mode!=Settings&&!compact()){
        int save=SaveDC(mem);IntersectClipRect(mem,0,toPx(top),rc.right,toPx(bottom));
        {Art a(mem,dpi);drawList(a);}
        RestoreDC(mem,save);
        if(toast){Art a(mem,dpi);drawInput(a);}
    }
    BitBlt(dc,0,0,rc.right,rc.bottom,mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);
}

Target View::hit(int x,int y){
    if(x<0||y<0||x>=w||y>=h)return {};
    if(mode!=Widget&&Box{w-47,13,37,37}.has(x,y))return {Close,0};
    if(mode==Settings) {
        if(y<53)return {Header,0};
        if(minimalBox.has(x,y))return {Theme,MinimalTheme};
        for(int i=0;i<=CustomTheme;i++)if(Box{themeX(i)-18,97,37,38}.has(x,y))return {Theme,i};
        for(int i=0;i<3;i++) {
            if(choiceBox(i,186).has(x,y))return {AppSize,i};
            if(choiceBox(i,271).has(x,y))return {TextSize,i};
        }
        if(y>=333&&y<372)return {TopSwitch,0};
        if(y>=372&&y<411)return {BootSwitch,0};
        if(Box{18,420,109,37}.has(x,y))return {Defaults,0};
        if(Box{w-116,420,93,36}.has(x,y))return {Done,0};
        return {};
    }
    if(y<top){
        if(mini()) {
            if(Box{w-51,5,40,38}.has(x,y))return {More,0};
            if(compact()&&x>=w-62&&y>=45)return {ExpandSmall,0};
            return {Header,0};
        }
        if(Box{w-88,12,37,39}.has(x,y))return {More,0};
        if(y<59)return {Header,0};
        if(searchBox().has(x,y))return {*query&&x>=w-56?ClearFilter:SearchBox,0};
        if(y>106&&x>16&&x<w-16)return {Filter,clamp((x-16)*4/(w-32),0,3)};
        return {};
    }
    if(compact())return {Header,0};
    if(inputBox().has(x,y))return {x>=w-59?Submit:Add,0};
    if(toast&&Box{w/2-82,bottom-38,164,34}.has(x,y))return {Notice,0};
    if(y>=bottom||x<11)return {};
    if(maxScroll()&&x>w-15) {
        Box b=thumb();
        return {y>=b.y&&y<b.y+b.h?Scroll:Track,0};
    }
    for(int i=0;i<rows.n;++i){
        Row r=rows[i];int yy=y-top+scroll-r.y;
        if(yy<0)break;
        if(yy>=r.h||r.y-scroll+r.h<=15||r.y-scroll>=bottom-top-15)continue;
        if(!r.id)return {mini()?Group:Nothing,0};
        if(abs(yy-r.h/2)<=20){
            if(x>=10&&x<=48)return {Check,r.id};
            if(!r.day&&x>=w-49&&x<=w-14)return {Star,r.id};
        }
        return {ItemText,r.id};
    }
    return {};
}
static void noticeReset(){
    widget.toast=manager.toast=0;
    if(widget.hwnd)KillTimer(widget.hwnd,TIMER_NOTICE);
    if(manager.hwnd)KillTimer(manager.hwnd,TIMER_NOTICE);
}
static void syncAll(View* changed=nullptr,int focusId=0,bool deleted=false){
    noticeReset();
    View* views[]={&widget,&manager};
    for(auto v:views)if(v->hwnd){
        if(v->editing&&!task(v->editing))setEdit(*v,0);
        if(v->selected&&!task(v->selected))v->selected=0;
        v->resetHover();v->reflow();
        if(v==changed){
            if(focusId)v->ensure(focusId);
            if(deleted){v->toast=1; SetTimer(v->hwnd,TIMER_NOTICE,4300,nullptr);}
        }
    }
    updateTray();
}
static void undo(View& v){
    int id=undoChange.id;if(undoLast(v.hwnd))syncAll(&v,id);
}
static void setEdit(View& v,int id){
    if(!v.hwnd||!v.input)return;
    if(!id){
        if(v.editing){v.editing=0;SetWindowTextW(v.input,v.saved);v.saved[0]=0;int n=GetWindowTextLengthW(v.input);SendMessageW(v.input,EM_SETSEL,n,n);}
    }else{
        Task* t=task(id);if(!t)return;
        View& other=v.mini()?manager:widget;
        if(other.hwnd&&other.editing==id){
            ShowWindow(other.hwnd,SW_SHOW);SetForegroundWindow(other.hwnd);SetFocus(other.input);return;
        }
        if(v.editing&&v.editing!=id){
            wchar_t current[MaxText+1];GetWindowTextW(v.input,current,MaxText+1);
            auto editingTask=task(v.editing);
            if(editingTask&&wcscmp(editingTask->text,current)){
                SetFocus(v.input);v.ensure(v.editing);MessageBeep(MB_ICONINFORMATION);return;
            }
        }
        if(!v.editing)GetWindowTextW(v.input,v.saved,MaxText+1);
        v.editing=id;SetWindowTextW(v.input,t->text);
        SendMessageW(v.input,EM_SETSEL,0,-1);v.ensure(id);
    }
    SetFocus(v.input);v.invalidate();
}
static void submit(View& v){
    if(v.ime)return;
    wchar_t s[MaxText+1];GetWindowTextW(v.input,s,MaxText+1);
    wchar_t* body=normalize(s);SetFocus(v.input);
    if(!*body)return;
    int id=v.editing;
    if(id){
        Task* t=task(id);
        if(t&&commit(v.hwnd,id,duplicate(t,body),findId(id))){
            setEdit(v,0);syncAll(&v,id);
        }
    }else{
        id=nextId++;
        if(commit(v.hwnd,id,makeTask(id,today,0,0,0,body),tasks.n)){
            SetWindowTextW(v.input,L"");v.selected=0;
            if(v.mode==Manager){if(v.tab>1)v.tab=1;SetWindowTextW(v.search,L"");}
            syncAll(&v,id);
        }
    }
}
enum Command {
    OpenFull=100,ShowWidget,MoveWidget,PinWidget,Topmost,Customize,Compact,Export,Directory,Startup,BackupDirectory,
    UndoIt,HideWidget,ExitApp,Modify=200,Complete,Mark,Remove,Up,Down,Copy,SendTop
};
static void clipText(HWND h,const wchar_t* s){
    size_t bytes=(wcslen(s)+1)*sizeof(wchar_t);HGLOBAL data=GlobalAlloc(GMEM_MOVEABLE,bytes);
    if(!data)return;
    auto p=GlobalLock(data);
    if(p){memcpy(p,s,bytes);GlobalUnlock(data);
        if(OpenClipboard(h)){
            EmptyClipboard();if(SetClipboardData(CF_UNICODETEXT,data))data=nullptr;
            CloseClipboard();
        }
    }
    if(data)GlobalFree(data);
}
static int neighbor(int from,int dir) {
    if(from<0||from>=tasks.n)return -1;
    Task* t=tasks[from];
    for(int p=from+dir;p>=0&&p<tasks.n;p+=dir)
        if(!tasks[p]->day&&tasks[p]->star==t->star)return p;
    return -1;
}
static void doItem(View& v,int id,int cmd){
    int i=findId(id);if(i<0)return;
    Task* t=tasks[i];
    if(cmd==Modify){setEdit(v,id);return;}
    if(cmd==Copy){clipText(v.hwnd,t->text);return;}
    if(cmd==Remove){if(commit(v.hwnd,id,nullptr,i))syncAll(&v,0,true);return;}
    if(!cmd)return;
    auto u=duplicate(t);int pos=i;
    if(cmd==Complete) {
        u->day=t->day?0:today;
        u->stamp=u->day?nowTicks():0;
    }else if(cmd==Mark&&!t->day)u->star=!u->star;
    else if((cmd==Up||cmd==Down||cmd==SendTop)&&!t->day) {
        pos=cmd==SendTop?0:neighbor(i,cmd==Up?-1:1);
        if(pos<0||pos==i){free(u);return;}
    } else {free(u);return;}
    if(commit(v.hwnd,id,u,pos))syncAll(&v,cmd==Complete&&u->day?0:id);
}
static int trackMenu(View& v,HMENU menu,POINT pt,UINT align=TPM_LEFTALIGN){
    SetForegroundWindow(v.hwnd);
    int id=TrackPopupMenuEx(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON|align,pt.x,pt.y,v.hwnd,nullptr);
    DestroyMenu(menu);PostMessageW(v.hwnd,WM_NULL,0,0);v.resetHover();v.invalidate();return id;
}
static void itemMenu(View& v,int id,POINT pt) {
    Task* t=task(id);if(!t)return;
    int i=findId(id);
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,0,Modify,L"编辑任务\tF2");
    AppendMenuW(m,0,Complete,t->day?L"恢复为待办\t空格":L"标记为完成\t空格");
    if(!t->day){
        AppendMenuW(m,t->star?MF_CHECKED:0,Mark,L"标为重要\tS");
        AppendMenuW(m,MF_SEPARATOR,0,nullptr);
        AppendMenuW(m,neighbor(i,-1)>=0?0:MF_GRAYED,Up,L"上移\tCtrl+↑");
        AppendMenuW(m,neighbor(i,1)>=0?0:MF_GRAYED,Down,L"下移\tCtrl+↓");
    }
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,0,Copy,L"复制文字\tCtrl+C");
    AppendMenuW(m,0,Remove,L"删除任务\tDel");
    doItem(v,id,trackMenu(v,m,pt));
}

static const wchar_t* RunKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static bool startupEnabled(){
    wchar_t path[1024];DWORD n=sizeof(path);
    return !testMode&&RegGetValueW(HKEY_CURRENT_USER,RunKey,L"DTList",RRF_RT_REG_SZ,nullptr,path,&n)==ERROR_SUCCESS&&*path;
}
static void switchBoot(HWND h){
    if(testMode)return;
    LONG err;
    if(autoLaunch)err=RegDeleteKeyValueW(HKEY_CURRENT_USER,RunKey,L"DTList");
    else {
        wchar_t file[MAX_PATH],value[MAX_PATH+32];
        if(!GetModuleFileNameW(nullptr,file,MAX_PATH))return;
        StringCchPrintfW(value,MAX_PATH+32,L"\"%s\" --startup",file);
        err=RegSetKeyValueW(HKEY_CURRENT_USER,RunKey,L"DTList",REG_SZ,value,(DWORD)(sizeof(wchar_t)*(wcslen(value)+1)));
    }
    if(err!=ERROR_SUCCESS)errorBox(h,L"Windows 未能更新登录启动选项。");
    autoLaunch=startupEnabled();settings.invalidate();
}
static void updateTray(){
    if(!tray.hWnd||testMode)return;
    StringCchPrintfW(tray.szTip,128,L"DT清单  ·  待办 %d 项，今天已完成 %d 项",widget.waiting,widget.finished);
    Shell_NotifyIconW(NIM_MODIFY,&tray);
}
// Listen only to activation of the shell's desktop thread. No polling,
// no injection and no global mouse or keyboard hooks.
static HWINEVENTHOOK desktopEvents;
static HWND desktopHost;
static void CALLBACK desktopActivated(HWINEVENTHOOK,DWORD,HWND h,LONG,LONG,DWORD,DWORD){
    if(widget.hwnd&&h&&h==desktopHost&&IsWindowVisible(widget.hwnd))
        SetTimer(widget.hwnd,TIMER_DESKTOP,140,nullptr);
}
static void followDesktop(){
    if(desktopEvents){UnhookWinEvent(desktopEvents);desktopEvents=nullptr;}
    desktopHost=GetShellWindow();DWORD pid=0;
    DWORD tid=desktopHost?GetWindowThreadProcessId(desktopHost,&pid):0;
    if(!testMode&&tid&&pid)
        desktopEvents=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,
            desktopActivated,pid,tid,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
}
static void onDesktop(){
    HWND h=widget.hwnd;
    if(!h||!IsWindowVisible(h)||!desktopHost||GetForegroundWindow()!=desktopHost)return;
    if(IsIconic(h)){ShowWindow(h,SW_SHOWNOACTIVATE);placeWidget();}
    if(prefs.top)return;
    // Keep just above the shell when Show desktop has put the shell in front.
    int remaining=4096;
    for(HWND p=GetWindow(h,GW_HWNDPREV);p&&--remaining;p=GetWindow(p,GW_HWNDPREV)){
        if(p!=desktopHost)continue;
        HWND before=GetWindow(desktopHost,GW_HWNDPREV);
        if(before==h)return;
        if(before&&(GetWindowLongPtrW(before,GWL_EXSTYLE)&WS_EX_TOPMOST))before=HWND_TOP;
        SetWindowPos(h,before,0,0,0,0,SWP_NOACTIVATE|SWP_NOMOVE|SWP_NOSIZE|SWP_NOOWNERZORDER);
        break;
    }
}
static void createTray(){
    if(testMode)return;
    followDesktop();
    tray.cbSize=sizeof(tray);tray.hWnd=widget.hwnd;tray.uID=1;
    tray.uFlags=NIF_MESSAGE|NIF_ICON|NIF_TIP;tray.hIcon=smallIcon;
    tray.uCallbackMessage=WM_TRAY;StringCchCopyW(tray.szTip,128,L"DT清单");
    Shell_NotifyIconW(NIM_ADD,&tray);updateTray();
}
static void toggleTop(){
    prefs.top=!prefs.top;
    SetWindowPos(widget.hwnd,prefs.top?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    writePrefs();settings.invalidate();
}
static void toggleCompact(){
    prefs.compact=!prefs.compact;
    placeWidget();writePrefs();
}
static void hideWidget(){
    if(testMode||Shell_NotifyIconW(NIM_MODIFY,&tray))ShowWindow(widget.hwnd,SW_HIDE);
    else errorBox(widget.hwnd,L"无法连接到系统托盘，组件会继续显示。");
}
static void displayWidget(bool enter=false){
    if(IsIconic(widget.hwnd))ShowWindow(widget.hwnd,SW_RESTORE);
    if(enter&&prefs.compact){prefs.compact=0;writePrefs();}
    placeWidget(true);ShowWindow(widget.hwnd,SW_SHOW);
    SetForegroundWindow(widget.hwnd);if(enter)SetFocus(widget.input);
}
static void mainMenu(View& v,POINT pt){
    HMENU m=CreatePopupMenu();
    autoLaunch=startupEnabled();
    if(v.mini())AppendMenuW(m,0,OpenFull,L"打开完整清单\tCtrl+F");
    else AppendMenuW(m,0,ShowWidget,L"显示桌面组件");
    AppendMenuW(m,0,Customize,L"外观与大小");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    bool shown=IsWindowVisible(widget.hwnd);
    AppendMenuW(m,prefs.anchor?MF_CHECKED:0,PinWidget,L"固定到右上角");
    AppendMenuW(m,prefs.anchor?0:MF_CHECKED,MoveWidget,L"移动位置（拖动日期）");
    AppendMenuW(m,prefs.top?MF_CHECKED:0,Topmost,L"组件始终置顶");
    AppendMenuW(m,0,Compact,prefs.compact?L"展开组件":L"收起组件");
    AppendMenuW(m,autoLaunch?MF_CHECKED:0,Startup,L"开机自启动");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    AppendMenuW(m,undoChange.id?0:MF_GRAYED,UndoIt,L"撤销上一步\tCtrl+Z");
    AppendMenuW(m,0,Export,L"导出全部任务…");
    AppendMenuW(m,0,Directory,L"打开数据文件夹");
    AppendMenuW(m,0,BackupDirectory,L"打开备份文件夹");
    AppendMenuW(m,MF_SEPARATOR,0,nullptr);
    if(shown||v.mini())AppendMenuW(m,0,shown?HideWidget:ShowWidget,shown?L"隐藏组件到托盘":L"显示桌面组件");
    AppendMenuW(m,0,ExitApp,L"退出 DT清单");
    int cmd=trackMenu(v,m,pt,TPM_RIGHTALIGN);
    switch(cmd) {
    case OpenFull:showManager();break;
    case ShowWidget:displayWidget();break;
    case PinWidget:{
        if(prefs.anchor){
            RECT r;GetWindowRect(widget.hwnd,&r);prefs.x=r.left;prefs.y=r.top;
        }
        prefs.anchor=!prefs.anchor;writePrefs();displayWidget();break;}
    case MoveWidget:{
        RECT r;GetWindowRect(widget.hwnd,&r);prefs.x=r.left;prefs.y=r.top;
        prefs.anchor=0;writePrefs();displayWidget();
        break;}
    case Topmost:toggleTop();break;
    case Compact:toggleCompact();displayWidget();break;
    case Customize:showSettings();break;
    case UndoIt:undo(v);break;
    case Export:exportText(v.hwnd);break;
    case Startup:switchBoot(v.hwnd);break;
    case BackupDirectory:ShellExecuteW(v.hwnd,L"open",replicaDir,nullptr,nullptr,SW_SHOWNORMAL);break;
    case Directory:ShellExecuteW(v.hwnd,L"open",folder,nullptr,nullptr,SW_SHOWNORMAL);break;
    case HideWidget:hideWidget();break;
    case ExitApp:PostMessageW(widget.hwnd,WM_CLOSE,0,0);break;
    }
}
static void applySetting(Kind k,int index){
    if(k==Theme){
        if(index==CustomTheme){
            static COLORREF custom[16]={0xffffff,0x86a356,0x747ae5,0xd49863,0xb5749c,0x5f99da,0x806353,0x515658};
            CHOOSECOLORW cc={};cc.lStructSize=sizeof(cc);cc.hwndOwner=settings.hwnd;
            cc.rgbResult=native(prefs.custom);cc.lpCustColors=custom;cc.Flags=CC_FULLOPEN|CC_RGBINIT;
            if(!ChooseColorW(&cc))return;
            prefs.custom=native(cc.rgbResult);
        }
        prefs.theme=index;
    }else if(k==AppSize){
        prefs.w=SizeW[index];prefs.h=SizeH[index];prefs.compact=0;
    }else if(k==TextSize)prefs.font=index;
    else if(k==Defaults){prefs.w=SizeW[1];prefs.h=SizeH[1];prefs.theme=0;prefs.font=1;prefs.compact=0;}
    resetStyle();placeWidget();writePrefs();
}
void View::act(Target target){
    int id=target.id;
    switch(target.k){
    case Close:case Done:PostMessageW(hwnd,WM_CLOSE,0,0);break;
    case More:{
        POINT p={toPx(mode==Manager?w-53:w-15),toPx(49)};
        ClientToScreen(hwnd,&p);mainMenu(*this,p);break;}
    case ExpandSmall:toggleCompact();break;
    case Header:case Nothing:SetFocus(hwnd);selected=0;invalidate();break;
    case Submit:submit(*this);break;
    case Add:if(editing)setEdit(*this,0);else SetFocus(input);break;
    case Check:case Star:case ItemText:
        SetFocus(hwnd);selected=id;
        if(target.k!=ItemText)doItem(*this,id,target.k==Check?Complete:Mark);
        invalidate();break;
    case Group:prefs.fold=!prefs.fold;writePrefs();reflow();break;
    case Notice:undo(*this);break;
    case Filter:tab=id;selected=0;scroll=0;reflow();break;
    case SearchBox:SetFocus(search);break;
    case ClearFilter:SetWindowTextW(search,L"");SetFocus(search);break;
    case TopSwitch:toggleTop();break;
    case BootSwitch:switchBoot(hwnd);break;
    case Theme:case AppSize:case TextSize:case Defaults:applySetting(target.k,id);break;
    default:break;
    }
}
void View::handleKey(int key,bool ctrl,bool shift){
    if(key==VK_ESCAPE){
        if(mode==Settings)PostMessageW(hwnd,WM_CLOSE,0,0);
        else if(editing)setEdit(*this,0);
        else if(mode==Manager && *query)SetWindowTextW(search,L"");
        else if(mode==Manager)PostMessageW(hwnd,WM_CLOSE,0,0);
        else {selected=0;SetFocus(hwnd);invalidate();}
        return;
    }
    if(mode==Settings){if(key==VK_RETURN)PostMessageW(hwnd,WM_CLOSE,0,0);return;}
    if(ctrl&&key=='F'){showManager(true);return;}
    if(ctrl&&key=='Z'){undo(*this);return;}
    if(ctrl&&key=='N'){if(compact())toggleCompact();if(editing)setEdit(*this,0);SetFocus(input);return;}
    if(key==VK_TAB){if(compact())toggleCompact();SetFocus(search&&GetFocus()==input?search:input);return;}
    if(ctrl&&(key==VK_UP||key==VK_DOWN)&&selected){doItem(*this,selected,key==VK_UP?Up:Down);return;}
    if(ctrl&&key=='C'&&selected){doItem(*this,selected,Copy);return;}
    if(key==VK_UP||key==VK_DOWN){
        int d=key==VK_DOWN?1:-1;
        int i=d>0?-1:rows.n;
        for(int k=0;k<rows.n;k++)if(rows[k].id==selected&&selected){i=k;break;}
        for(i+=d;i>=0&&i<rows.n;i+=d)if(rows[i].id){
            selected=rows[i].id;SetFocus(hwnd);ensure(selected);break;
        }
    }else if(selected) {
        if(key==VK_DELETE)doItem(*this,selected,Remove);
        if(key==VK_SPACE)doItem(*this,selected,Complete);
        if(key==VK_F2||key==VK_RETURN)doItem(*this,selected,Modify);
        if(key=='S'&&!ctrl)doItem(*this,selected,Mark);
    }else if(key==VK_RETURN){if(compact())toggleCompact();SetFocus(input);}
}

static bool composing(HWND e){
    HIMC imc=ImmGetContext(e);if(!imc)return false;
    bool value=ImmGetCompositionStringW(imc,GCS_COMPSTR,nullptr,0)>0;
    ImmReleaseContext(e,imc);return value;
}
static LRESULT CALLBACK editProc(HWND e,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR id,DWORD_PTR ref) {
    View& v=*(View*)ref;bool search=id==2;
    bool ctrl=(GetKeyState(VK_CONTROL)&0x8000)!=0,shift=(GetKeyState(VK_SHIFT)&0x8000)!=0;
    switch(msg){
    case WM_IME_STARTCOMPOSITION:v.ime=(int)id;break;
    case WM_IME_ENDCOMPOSITION:v.ime=0;break;
    case WM_KEYDOWN:
        if(v.ime||wp==VK_PROCESSKEY||((wp==VK_RETURN||wp==VK_ESCAPE)&&composing(e)))break;
        if(wp==VK_RETURN) {
            if(!(lp&(1LL<<30))){
                if(search){v.selected=0;v.handleKey(VK_DOWN,false,false);}
                else submit(v);
            }
            return 0;
        }
        if(wp==VK_ESCAPE){
            if(search&&*v.query)SetWindowTextW(e,L"");
            else if(v.editing)setEdit(v,0);
            else SetFocus(v.hwnd);
            return 0;
        }
        if(ctrl&&wp=='A'){SendMessageW(e,EM_SETSEL,0,-1);return 0;}
        if(wp==VK_TAB||(ctrl&&(wp=='F'||wp=='N'||(wp=='Z'&&!GetWindowTextLengthW(e))))) {
            v.handleKey((int)wp,ctrl,shift);return 0;
        }
        if(wp==VK_UP&&!GetWindowTextLengthW(e)&&!search){v.selected=0;v.handleKey(VK_UP,false,false);return 0;}
        break;
    case WM_CHAR:
        if(wp==13||wp==27||wp==9||(ctrl&&(wp==1||wp==6||wp==14||(wp==26&&!GetWindowTextLengthW(e)))))return 0;
        break;
    case WM_MOUSEWHEEL:return SendMessageW(v.hwnd,msg,wp,lp);
    case WM_SETFOCUS:case WM_KILLFOCUS:{
        if(msg==WM_KILLFOCUS)v.ime=0;
        auto result=DefSubclassProc(e,msg,wp,lp);
        v.invalidate();
        // Repaint before returning from the focus change, even before the first key.
        RedrawWindow(e,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_UPDATENOW);
        return result;}
    case WM_PAINT:case WM_PRINTCLIENT:{
        auto result=DefSubclassProc(e,msg,wp,lp);
        if(GetFocus()!=e&&!v.ime&&!GetWindowTextLengthW(e)){
            HDC dc=msg==WM_PAINT?GetDC(e):(HDC)wp;RECT r;GetClientRect(e,&r);
            if(dc){
                label(dc,v.dpi,{0,0,v.dip(r.right)-3,v.dip(r.bottom)},search?v.fonts.medium:v.fonts.body,
                  mix(pal.bg,pal.fg,pal.dark?62:48),search?L"搜索任务":v.editing?L"修改计划…":L"输入计划…");
                if(msg==WM_PAINT)ReleaseDC(e,dc);
            }
        }
        return result;}
    case WM_NCDESTROY:RemoveWindowSubclass(e,editProc,id);break;
    }
    return DefSubclassProc(e,msg,wp,lp);
}
static HWND makeEdit(View& v,int id){
    HWND e=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_LEFT|ES_AUTOHSCROLL|WS_TABSTOP,
        0,0,10,10,v.hwnd,(HMENU)(INT_PTR)id,app,nullptr);
    if(e){
        SetWindowSubclass(e,editProc,id,(DWORD_PTR)&v);
        SendMessageW(e,EM_SETLIMITTEXT,id==1?MaxText:128,0);
    }
    return e;
}
static RECT workArea(HMONITOR m) {
    MONITORINFO mi={};mi.cbSize=sizeof(mi);
    if(!GetMonitorInfoW(m,&mi))SystemParametersInfoW(SPI_GETWORKAREA,0,&mi.rcWork,0);
    return mi.rcWork;
}
static HMONITOR anchorMonitor(){
    return MonitorFromPoint(POINT{prefs.x,prefs.y},MONITOR_DEFAULTTONEAREST);
}
static RECT widgetBounds(int dpi){
    RECT r=workArea(anchorMonitor());int margin=px(19,dpi);
    int w=low(px(prefs.w,dpi),r.right-r.left-2*margin);
    int h=low(px(prefs.compact?WidgetHeader:prefs.h,dpi),r.bottom-r.top-2*margin);
    int x=prefs.anchor?r.right-margin-w:clamp(prefs.x,r.left,r.right-w);
    int y=prefs.anchor?r.top+margin:clamp(prefs.y,r.top,r.bottom-h);
    return {x,y,x+w,y+h};
}
static void placeWidget(bool active){
    if(!widget.hwnd)return;
    RECT b=widgetBounds(widget.dpi);widget.adjust=true;
    SetWindowPos(widget.hwnd,prefs.top?HWND_TOPMOST:HWND_TOP,b.left,b.top,b.right-b.left,b.bottom-b.top,
        SWP_NOACTIVATE|(active?0:SWP_NOZORDER));
    widget.layout();widget.adjust=false;
}
static void trimWindow(View& v) {
    int round=2,dark=pal.dark;
    COLORREF border=native(pal.edge);
    DwmSetWindowAttribute(v.hwnd,33,&round,sizeof(round));
    DwmSetWindowAttribute(v.hwnd,34,&border,sizeof(border));
    DwmSetWindowAttribute(v.hwnd,20,&dark,sizeof(dark));
    MARGINS edge={1,1,1,1};DwmExtendFrameIntoClientArea(v.hwnd,&edge);
}
static void resetStyle(){
    selectPalette();
    if(fieldBrush)DeleteObject(fieldBrush);
    fieldBrush=CreateSolidBrush(native(pal.field));
    View* views[]={&widget,&manager,&settings};
    for(auto v:views)if(v->hwnd){
        trimWindow(*v);v->refreshFonts();v->layout();
        RedrawWindow(v->hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
    }
}
static void dateRefresh(){
    SYSTEMTIME st;GetLocalTime(&st);int old=today;today=dateOf(st);dateNow=st;
    if(widget.hwnd) {
        auto ms=((23-st.wHour)*3600+(59-st.wMinute)*60+60-st.wSecond)*1000-st.wMilliseconds;
        SetTimer(widget.hwnd,TIMER_DATE,ms+350,nullptr);
        if(old!=today){widget.scroll=0;syncAll();}
    }
}
static HWND createView(View& v,int mode){
    v.mode=mode;v.initial=true;v.dpi=mode==Widget?GetDpiForSystem():widget.dpi;
    RECT r;
    if(mode==Widget)r=widgetBounds(v.dpi);
    else{
        RECT wa=workArea(MonitorFromWindow(widget.hwnd,MONITOR_DEFAULTTONEAREST));
        int width=low(v.toPx(mode==Manager?492:SettingsW),wa.right-wa.left-16);
        int height=low(v.toPx(mode==Manager?622:SettingsH),wa.bottom-wa.top-16);
        int x=(wa.left+wa.right-width)/2,y=(wa.top+wa.bottom-height)/2;
        if(mode==Settings&&!manager.hwnd&&IsWindowVisible(widget.hwnd)){
            RECT b;GetWindowRect(widget.hwnd,&b);
            if(b.left-v.toPx(14)-width>=wa.left)x=b.left-v.toPx(14)-width;
            else if(b.right+v.toPx(14)+width<=wa.right)x=b.right+v.toPx(14);
            y=clamp(b.top,wa.top,wa.bottom-height);
        }
        r={x,y,x+width,y+height};
    }
    DWORD ex=mode==Manager?WS_EX_APPWINDOW:WS_EX_TOOLWINDOW;
    if(prefs.top&&mode!=Manager)ex|=WS_EX_TOPMOST;
    DWORD style=WS_POPUP|WS_CLIPCHILDREN|WS_CLIPSIBLINGS;
    if(mode!=Settings)style|=WS_THICKFRAME;
    if(mode==Manager)style|=WS_SYSMENU|WS_MINIMIZEBOX;
    HWND h=CreateWindowExW(ex,mode==Widget?(testMode?ClassTest:ClassWidget):ClassPanel,
        mode==Settings?L"DT清单 · 外观与设置":mode==Widget?L"DT清单":L"DT清单 · 完整清单",style,
        r.left,r.top,r.right-r.left,r.bottom-r.top,nullptr,nullptr,app,&v);
    v.initial=false;return h;
}
static void showManager(bool search){
    if(!manager.hwnd&&!createView(manager,Manager))return;
    ShowWindow(manager.hwnd,IsIconic(manager.hwnd)?SW_RESTORE:SW_SHOW);SetForegroundWindow(manager.hwnd);
    if(search){
        manager.tab=0;manager.reflow();SetFocus(manager.search);SendMessageW(manager.search,EM_SETSEL,0,-1);
    }
}
static void showSettings(){
    autoLaunch=startupEnabled();
    if(!settings.hwnd&&!createView(settings,Settings))return;
    ShowWindow(settings.hwnd,SW_SHOW);SetForegroundWindow(settings.hwnd);
}
static LRESULT nonClient(View& v,int x,int y){
    if(!v.w||!v.h)return HTCLIENT;
    if(v.mode!=Settings&&!v.compact()){
        bool anchored=v.mini()&&prefs.anchor;
        bool l=x<6,r=!anchored&&x>=v.w-6,t=!anchored&&y<6,b=y>=v.h-6;
        if(b&&x<16)return HTBOTTOMLEFT;
        if(b&&!anchored&&x>=v.w-16)return HTBOTTOMRIGHT;
        if(l)return t?HTTOPLEFT:b?HTBOTTOMLEFT:HTLEFT;
        if(r)return t?HTTOPRIGHT:b?HTBOTTOMRIGHT:HTRIGHT;
        if(t)return HTTOP;
        if(b)return HTBOTTOM;
    }
    if((!v.mini()||!prefs.anchor)&&v.hit(x,y).k==Header)return HTCAPTION;
    return HTCLIENT;
}
static void updateHover(View& v,int x,int y){
    if(v.down.k==Scroll){
        auto thumb=v.thumb();
        v.scroll=clamp(v.startOff+MulDiv(y-v.dragY,v.maxScroll(),high(1,v.bottom-v.top-8-thumb.h)),0,v.maxScroll());
        v.invalidate();return;
    }
    Target hit=v.hit(x,y);
    if(v.hover!=hit){v.hover=hit;v.invalidate();}
    if(!v.tracking){
        TRACKMOUSEEVENT tr={sizeof(tr),TME_LEAVE,v.hwnd,0};TrackMouseEvent(&tr);v.tracking=true;
    }
}

static LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    if(m==WM_NCCREATE){
        auto cs=(CREATESTRUCTW*)lp;
        auto v=(View*)cs->lpCreateParams;
        v->hwnd=h;SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)v);
        v->dpi=(int)GetDpiForWindow(h);if(!v->dpi)v->dpi=96;
    }
    auto ptr=(View*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(!ptr)return DefWindowProcW(h,m,wp,lp);
    auto& v=*ptr;
    if(taskbarCreated&&m==taskbarCreated&&v.mini()){createTray();return 0;}
    int x=v.dip(GET_X_LPARAM(lp)),y=v.dip(GET_Y_LPARAM(lp));
    switch(m){
    case WM_CREATE:
        trimWindow(v);
        if(v.mode!=Settings){
            v.input=makeEdit(v,1);
            if(v.mode==Manager)v.search=makeEdit(v,2);
            if(!v.input||(v.mode==Manager&&!v.search))return -1;
        }
        v.refreshFonts();v.layout();return 0;
    case WM_NCCALCSIZE:return 0;
    case WM_NCHITTEST:{
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};ScreenToClient(h,&p);
        return nonClient(v,v.dip(p.x),v.dip(p.y));}
    case WM_GETMINMAXINFO:{
        auto info=(MINMAXINFO*)lp;int width=v.mode==Manager?390:270,height=v.mode==Manager?368:250;
        info->ptMinTrackSize={v.toPx(width),v.toPx(v.compact()?WidgetHeader:height)};
        return 0;}
    case WM_SIZING:{
        if(v.mini()&&prefs.anchor){
            auto b=(RECT*)lp;auto wa=workArea(anchorMonitor());
            b->left=high(b->left,wa.left);b->bottom=low(b->bottom,wa.bottom);
            return TRUE;
        }
        break;}
    case WM_SIZE:
        if(wp!=SIZE_MINIMIZED&&v.fonts.date)v.layout();
        return 0;
    case WM_EXITSIZEMOVE:
        if(v.mini()){
            RECT b;GetWindowRect(h,&b);
            if(!prefs.anchor){prefs.x=b.left;prefs.y=b.top;}
            if(!prefs.compact){prefs.w=v.w;prefs.h=v.h;}
            placeWidget();writePrefs();settings.invalidate();
        }
        return 0;
    case WM_DPICHANGED:{
        v.dpi=HIWORD(wp);v.refreshFonts();auto r=(RECT*)lp;
        if(v.mini()&&prefs.anchor&&!v.adjust)placeWidget();
        else SetWindowPos(h,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
        v.layout();return 0;}
    case WM_DISPLAYCHANGE:case WM_SETTINGCHANGE:
        if(v.mini()&&!v.initial&&(m==WM_DISPLAYCHANGE||wp==SPI_SETWORKAREA))placeWidget();
        break;
    case WM_POWERBROADCAST:case WM_TIMECHANGE:
        if(v.mini())dateRefresh();
        break;
    case WM_ACTIVATE:
        if(LOWORD(wp)!=WA_INACTIVE&&v.mini()&&!v.initial)dateRefresh();
        v.invalidate();break;
    case WM_SYSCOMMAND:
        if((wp&0xfff0)==SC_MINIMIZE&&v.mini())return 0;
        if((wp&0xfff0)==SC_MAXIMIZE&&v.mode!=Manager)return 0;
        break;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);v.paint(dc);EndPaint(h,&ps);return 0;}
    case WM_PRINTCLIENT:v.paint((HDC)wp);return 0;
    case WM_CTLCOLOREDIT:
        SetBkColor((HDC)wp,native(pal.field));SetTextColor((HDC)wp,native(pal.fg));return (LRESULT)fieldBrush;
    case WM_COMMAND:
        if(HIWORD(wp)==EN_CHANGE) {
            if((HWND)lp==v.search&&v.search){
                GetWindowTextW(v.search,v.query,130);v.scroll=0;v.selected=0;v.reflow();
            }
            InvalidateRect((HWND)lp,nullptr,TRUE);v.invalidate();
        }
        if(HIWORD(wp)==EN_MAXTEXT)MessageBeep(MB_ICONINFORMATION);
        return 0;
    case WM_LBUTTONDOWN:
        v.down=v.hit(x,y);
        if(v.down.k==Add&&!v.editing)SetFocus(v.input);
        if(v.down.k==Track){
            int direction=y<v.thumb().y?-1:1;
            v.scroll=clamp(v.scroll+direction*(v.bottom-v.top-30),0,v.maxScroll());v.invalidate();
        }
        if(v.down.k==Scroll){v.dragY=y;v.startOff=v.scroll;}
        SetCapture(h);return 0;
    case WM_LBUTTONUP:{
        Target t=v.down;
        v.down={};if(GetCapture()==h)ReleaseCapture();
        if(t==v.hit(x,y))v.act(t);return 0;}
    case WM_CAPTURECHANGED:v.down={};return 0;
    case WM_LBUTTONDBLCLK:{
        auto t=v.hit(x,y);
        if(t.k==ItemText)setEdit(v,t.id);
        else if(t.k==Header&&v.mini())toggleCompact();
        return 0;}
    case WM_NCLBUTTONDBLCLK:if(wp==HTCAPTION){if(v.mini())toggleCompact();return 0;}break;
    case WM_CONTEXTMENU:{
        if(v.mode==Settings)return 0;
        if((HWND)wp!=h)break;
        POINT p={GET_X_LPARAM(lp),GET_Y_LPARAM(lp)},q=p;
        if(p.x==-1&&p.y==-1){
            p={v.toPx(v.w/2),v.toPx(v.h/2)};ClientToScreen(h,&p);
            if(v.selected)itemMenu(v,v.selected,p);else mainMenu(v,p);
            return 0;
        }
        ScreenToClient(h,&q);Target t=v.hit(v.dip(q.x),v.dip(q.y));
        if(t.k==ItemText||t.k==Check||t.k==Star){SetFocus(h);v.selected=t.id;itemMenu(v,t.id,p);}
        else mainMenu(v,p);
        return 0;}
    case WM_SETCURSOR:
        if(LOWORD(lp)==HTCLIENT){
            POINT p;GetCursorPos(&p);ScreenToClient(h,&p);Kind k=v.hit(v.dip(p.x),v.dip(p.y)).k;
            auto cursor=k==Nothing||k==Header||k==ItemText||k==Scroll||k==Track?IDC_ARROW:
                        k==SearchBox||(k==Add&&!v.editing)?IDC_IBEAM:IDC_HAND;
            SetCursor(LoadCursor(nullptr,cursor));return TRUE;
        }
        break;
    case WM_MOUSEMOVE:updateHover(v,x,y);return 0;
    case WM_MOUSELEAVE:v.tracking=false;v.hover={};v.invalidate();return 0;
    case WM_MOUSEWHEEL:{
        if(!v.maxScroll()||v.compact())return 0;
        v.scroll=clamp(v.scroll-MulDiv(GET_WHEEL_DELTA_WPARAM(wp),88,WHEEL_DELTA),0,v.maxScroll());
        v.hover={};v.invalidate();return 0;}
    case WM_KEYDOWN:v.handleKey((int)wp,GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0);return 0;
    case WM_TIMER:
        if(wp==TIMER_DATE)dateRefresh();
        else if(wp==TIMER_DESKTOP){KillTimer(h,TIMER_DESKTOP);onDesktop();}
        else if(wp==TIMER_NOTICE){KillTimer(h,TIMER_NOTICE);v.toast=0;v.invalidate();}
        return 0;
    case WM_WAKEUP:displayWidget(true);return 0;
    case WM_TRAY:
        if(lp==WM_LBUTTONUP)displayWidget(true);
        else if(lp==WM_RBUTTONUP){POINT pt;GetCursorPos(&pt);mainMenu(widget,pt);}
        return 0;
    case WM_QUERYENDSESSION:return TRUE;
    case WM_ENDSESSION:if(wp&&v.mini())ensureSaved();return 0;
    case WM_CLOSE:
        if(v.mini()){
            if(quitting)return 0;
            quitting=true;
            ensureSaved();
            if(manager.hwnd)DestroyWindow(manager.hwnd);
            if(settings.hwnd)DestroyWindow(settings.hwnd);
        }
        DestroyWindow(h);return 0;
    case WM_DESTROY:
        if(v.mini()){
            if(desktopEvents){UnhookWinEvent(desktopEvents);desktopEvents=nullptr;}
            if(!testMode)Shell_NotifyIconW(NIM_DELETE,&tray);
            PostQuitMessage(0);
        }
        return 0;
    case WM_NCDESTROY:{
        auto res=DefWindowProcW(h,m,wp,lp);
        SetWindowLongPtrW(h,GWLP_USERDATA,0);
        v.fonts.destroy();v.rows.dispose();v={};return res;}
    }
    return DefWindowProcW(h,m,wp,lp);
}
static bool registerWindow(const wchar_t* name) {
    WNDCLASSEXW wc={};wc.cbSize=sizeof(wc);wc.style=CS_DBLCLKS;
    wc.hInstance=app;wc.lpfnWndProc=windowProc;wc.lpszClassName=name;
    wc.hIcon=appIcon;wc.hIconSm=smallIcon;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    return RegisterClassExW(&wc)!=0;
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR cmd,int){
    app=instance;testMode=lstrcmpiW(cmd,L"--test")==0;
    HANDLE lock=CreateMutexW(nullptr,FALSE,testMode?L"Local\\DTList_12F96_Preview":L"Local\\DTList_12F96");
    if(!lock)return 1;
    if(GetLastError()==ERROR_ALREADY_EXISTS){
        auto h=FindWindowW(testMode?ClassTest:ClassWidget,nullptr);
        if(h&&lstrcmpiW(cmd,L"--startup")!=0){DWORD pid;GetWindowThreadProcessId(h,&pid);AllowSetForegroundWindow(pid);PostMessageW(h,WM_WAKEUP,0,0);}
        CloseHandle(lock);return 0;
    }
    if(!initLocation()||!loadPreferences()||!loadData()){
        errorBox(nullptr,L"无法安全读取或保存清单。请检查 %LOCALAPPDATA%\\DTList 和本地“DT清单备份”目录是否可用。现有数据不会被空清单覆盖。");return 1;
    }
    dateRefresh();resetStyle();
    ULONG_PTR token;GdiplusStartupInput input;
    if(GdiplusStartup(&token,&input,nullptr)!=Ok)return 1;
    INITCOMMONCONTROLSEX icc={sizeof(icc),ICC_STANDARD_CLASSES};InitCommonControlsEx(&icc);
    appIcon=(HICON)LoadImageW(app,MAKEINTRESOURCEW(101),IMAGE_ICON,48,48,LR_DEFAULTCOLOR);
    smallIcon=(HICON)LoadImageW(app,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR);
    taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    if(!registerWindow(testMode?ClassTest:ClassWidget)||!registerWindow(ClassPanel)||!createView(widget,Widget)){
        errorBox(nullptr,L"未能创建 DT清单窗口。");return 1;
    }
    placeWidget();dateRefresh();createTray();
    ShowWindow(widget.hwnd,SW_SHOWNOACTIVATE);UpdateWindow(widget.hwnd);
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){
        TranslateMessage(&msg);DispatchMessageW(&msg);
    }
    clearTasks();tasks.dispose();free(undoChange.before);
    if(fieldBrush)DeleteObject(fieldBrush);
    if(smallIcon)DestroyIcon(smallIcon);
    if(appIcon)DestroyIcon(appIcon);
    GdiplusShutdown(token);CloseHandle(lock);return 0;
}
