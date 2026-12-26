#pragma once
using namespace Gdiplus;
using Ink = unsigned; // RRGGBB
static Color color(Ink c, int a=255){return Color((BYTE)a,(BYTE)(c>>16),(BYTE)(c>>8),(BYTE)c);}
static COLORREF native(Ink c) {return RGB((c>>16)&255,(c>>8)&255,c&255);}
static Ink mix(Ink a,Ink b,int percent){
    int q=100-percent;
    return (((a>>16)*q+(b>>16)*percent)/100<<16)
        |((((a>>8&255)*q+(b>>8&255)*percent)/100)<<8)
        |(((a&255)*q+(b&255)*percent)/100);
}
static int luminance(Ink c){return ((c>>16)*299+(c>>8&255)*587+(c&255)*114)/1000;}
static const Ink themes[]={0x187c69,0x3979bf,0x8060b8,0xbf5773,0xb86629,0x75d6bc};
static const wchar_t* labels[]={L"松青",L"湖蓝",L"藤紫",L"玫瑰",L"暖橙",L"夜色",L"自选",L"极简黑"};
struct Palette {
    Ink bg,fg,muted,line,light,accent,accentInk,field,hover,gold,edge,quiet,sky,land;
    bool dark;
};
static Palette pal;
static void selectPalette(){
    bool dark=prefs.theme==NightTheme||prefs.theme==MinimalTheme;
    Ink a=prefs.theme==CustomTheme?(Ink)prefs.custom:themes[dark?NightTheme:prefs.theme];
    if(!dark && luminance(a)>160)a=mix(a,0x0b2221,(luminance(a)-154)*100/(luminance(a)-26));
    Ink fg=dark?0xeff2fb:mix(0x1b2026,a,13),bg=dark?0x20242e:0xffffff;
    pal={bg,fg,dark?0xa7b3c4:mix(fg,bg,37),mix(bg,fg,dark?13:9),mix(bg,a,dark?15:12),
         a,dark?0x143833u:0xffffffu,mix(bg,a,dark?8:6),mix(bg,a,dark?11:5),
         dark?0xf4be68u:0xe9a032u,mix(bg,fg,16),mix(bg,fg,dark?49:38),
         dark?0x252e46:mix(0xffffff,a,11),dark?0x598da2:mix(a,0x143d44,17),dark};
}
static int px(int logical,int dpi){return MulDiv(logical,dpi,96);}
static int units(int pixel,int dpi){return MulDiv(pixel,96,dpi);}
struct Fonts {
    HFONT date,day,sub,body,small,medium,emphasis,title,button,deleted;
    void destroy(){
        HFONT handles[]={date,day,sub,body,small,medium,emphasis,title,button,deleted}; for(HFONT f:handles) if(f)DeleteObject(f);
        *this={};
    }
    void create(int dpi){
        destroy();
        auto make=[dpi](int size,int weight=400,bool strike=false){
            return CreateFontW(-px(size,dpi),0,0,0,weight,FALSE,FALSE,strike,DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH|FF_DONTCARE,L"Microsoft YaHei UI");
        };
        date=make(24,700);day=make(14,600);sub=make(12);small=make(11);
        body=make(13+prefs.font*2);deleted=make(13+prefs.font*2,400,true);
        medium=make(14);emphasis=make(15,700); title=make(21,700);button=make(13,600);
    }
};
struct Box {
    int x,y,w,h;
    bool has(int a,int b)const{return a>=x&&a<x+w&&b>=y&&b<y+h;}
    RECT rect(int dpi)const{return {px(x,dpi),px(y,dpi),px(x+w,dpi),px(y+h,dpi)};}
};
static int labelWidth(HDC dc,HFONT font,const wchar_t* s,int dpi){
    HGDIOBJ old=SelectObject(dc,font); SIZE size={};
    GetTextExtentPoint32W(dc,s,(int)wcslen(s),&size);SelectObject(dc,old);
    return units(size.cx,dpi);
}
static void label(HDC dc,int dpi,Box box,HFONT font,Ink ink,const wchar_t* s,UINT align=DT_LEFT,bool wrap=false) {
    RECT r=box.rect(dpi);HGDIOBJ old=SelectObject(dc,font);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,native(ink));
    DrawTextW(dc,s,-1,&r,align|DT_NOPREFIX|DT_END_ELLIPSIS|(wrap?(DT_WORDBREAK|DT_EDITCONTROL):(DT_VCENTER|DT_SINGLELINE)));
    SelectObject(dc,old);
}
static void roundPath(GraphicsPath& p,float x,float y,float w,float h,float r) {
    float d=2*r;
    p.AddArc(x,y,d,d,180.f,90.f);p.AddArc(x+w-d,y,d,d,270.f,90.f);
    p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);p.AddArc(x,y+h-d,d,d,90.f,90.f);
    p.CloseFigure();
}
struct Art {
    Graphics g;int dpi;
    Art(HDC dc,int d):g(dc),dpi(d){
        g.SetPageUnit(UnitPixel);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetPixelOffsetMode(PixelOffsetModeHalf);
        g.ScaleTransform(d/96.f,d/96.f);
    }
    void text(Box b,HFONT f,Ink c,const wchar_t* s,UINT align=DT_LEFT,bool wrap=false){
        auto dc=g.GetHDC();label(dc,dpi,b,f,c,s,align,wrap);g.ReleaseHDC(dc);
    }
    int measure(HFONT f,const wchar_t* s) {
        auto dc=g.GetHDC();int n=labelWidth(dc,f,s,dpi);g.ReleaseHDC(dc);return n;
    }
    void line(float x1,float y1,float x2,float y2,Ink i,float w=1,int alpha=255){
        Pen p(color(i,alpha),w);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g.DrawLine(&p,x1,y1,x2,y2);
    }
    void fill(float x,float y,float w,float h,Ink c,int alpha=255) {
        SolidBrush b(color(c,alpha));g.FillRectangle(&b,x,y,w,h);
    }
    void round(float x,float y,float w,float h,float r,Ink c,int alpha=255) {
        GraphicsPath p;roundPath(p,x,y,w,h,r);SolidBrush b(color(c,alpha));g.FillPath(&b,&p);
    }
    void frame(float x,float y,float w,float h,float r,Ink c,float sw=1) {
        GraphicsPath p;roundPath(p,x,y,w,h,r);Pen b(color(c),sw);g.DrawPath(&b,&p);
    }
    void disk(float x,float y,float r,Ink c,int alpha=255){
        SolidBrush b(color(c,alpha));g.FillEllipse(&b,x-r,y-r,r+r,r+r);
    }
    void circle(float x,float y,float r,Ink c,float w=1.5f){
        Pen p(color(c),w);g.DrawEllipse(&p,x-r,y-r,r+r,r+r);
    }
    void check(float x,float y,float k,Ink c) {
        PointF pts[]={{x-k*4.2f,y-k*.1f},{x-k*1.25f,y+k*2.8f},{x+k*4.35f,y-k*3.2f}};
        Pen p(color(c),1.65f*k);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);p.SetLineJoin(LineJoinRound);
        g.DrawLines(&p,pts,3);
    }
    void close(float x,float y,Ink c,float r=4.5f){
        line(x-r,y-r,x+r,y+r,c,1.6f);line(x+r,y-r,x-r,y+r,c,1.6f);
    }
    void dots(float x,float y,Ink c){
        for(int i=-1;i<=1;i++)disk(x+i*5.6f,y,1.48f,c);
    }
    void star(float x,float y,bool filled,Ink c) {
        PointF pts[]={{0,-8.2f},{2.5f,-2.8f},{8.2f,-2.25f},{4.05f,1.9f},{5.1f,7.6f},
                      {0,4.6f},{-5.1f,7.6f},{-4.05f,1.9f},{-8.2f,-2.25f},{-2.5f,-2.8f}};
        for(auto& pt:pts){pt.X+=x;pt.Y+=y;}
        Pen p(color(c),1.4f); p.SetLineJoin(LineJoinRound);
        if(filled){SolidBrush b(color(c));g.FillPolygon(&b,pts,10);}
        g.DrawPolygon(&p,pts,10);
    }
    void sparkle(float x,float y,float r,Ink i){
        GraphicsPath p;
        p.AddBezier(x,y-r,x+r*.1f,y-r*.26f,x+r*.26f,y-r*.1f,x+r,y);
        p.AddBezier(x+r,y,x+r*.26f,y+r*.1f,x+r*.1f,y+r*.26f,x,y+r);
        p.AddBezier(x,y+r,x-r*.1f,y+r*.26f,x-r*.26f,y+r*.1f,x-r,y);
        p.AddBezier(x-r,y,x-r*.26f,y-r*.1f,x-r*.1f,y-r*.26f,x,y-r);
        SolidBrush b(color(i));g.FillPath(&b,&p);
    }
    void progress(float x,float y,int done,int all) {
        circle(x,y,6.25f,mix(pal.sky,pal.accent,25),2.1f);
        if(all && done==all) {disk(x,y,7.4f,pal.accent);check(x,y,.86f,pal.accentInk);}
        else if(all&&done) {
            Pen p(color(pal.accent),2.1f);p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawArc(&p,x-6.25f,y-6.25f,12.5f,12.5f,-90.f,360.f*done/all);
        } else disk(x,y,2.1f,pal.accent);
    }
};

// A small landscape rendered in logical units. The sky expands with the title,
// while the illustration stays at the trailing edge of the widget.
static void scenery(Art& a,int width,int height,bool illustrated) {
    auto& g=a.g;auto st=g.Save();
    g.SetClip(RectF(0.f,0.f,(float)width,(float)height));
    const bool night=pal.dark;
    Ink haze=night?0x464360:mix(0xfff9ea,pal.sky,26);
    Ink sky=pal.sky,land=pal.land;
    LinearGradientBrush wash(PointF(0.f,-1.f),PointF(0.f,height+1.f),color(sky),color(night?0x293745:mix(sky,0xffffff,81)));
    g.FillRectangle(&wash,-1,0,width+3,height);
    if(illustrated) {
        float k=clamp(width-152,136,211)/182.f,ky=height/104.f;
        g.TranslateTransform(width-182*k,0.f);
        g.ScaleTransform(k,ky);
        // The terrain spans the right side, while the sun and moon stay round.
        auto orb=g.Save();
        g.TranslateTransform(104.f,0.f);
        g.ScaleTransform(ky/k,1.f);
        g.TranslateTransform(-104.f,0.f);
        a.disk(104,58,57,haze,42);a.disk(104,58,43,haze,74);
        if(night) {
            a.disk(104,49,14,0xffe6b4);a.disk(110,44,13,mix(sky,haze,22));
            a.sparkle(75,36,3,0xffecbe);a.sparkle(130,42,2.5f,0xffecbe);a.sparkle(43,50,2,0xffffff);
        } else {
            LinearGradientBrush sun(PointF(100.f,31.f),PointF(100.f,67.f),color(0xffcb68),color(0xffe4a0));
            g.FillEllipse(&sun,88.f,34.f,32.f,32.f);
            a.round(56,49,42,3.4f,1.7f,0xffffff,176);a.round(65,45,18,5,2.5f,0xffffff,150);
            a.round(117,56,25,2.8f,1.4f,0xffffff,185);
            auto gull=[&](float x,float y,float s) {
                Pen pen(color(mix(pal.accent,pal.fg,26),210),1.25f);
                pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
                g.DrawBezier(&pen,x-5*s,y-2*s,x-3*s,y-2*s,x-s,y-s,x,y+s);
                g.DrawBezier(&pen,x,y+s,x+s,y-1.6f*s,x+3*s,y-3*s,x+6*s,y-3.6f*s);
            };
            if(width>=305)gull(55,31,.86f); gull(69,25,.6f);
        }
        g.Restore(orb);
        auto hill=[&](Ink tone,PointF* pts,int n) {
            GraphicsPath path;path.AddBeziers(pts,n);
            path.AddLine(pts[n-1],PointF(pts[n-1].X,110));path.AddLine(pts[n-1].X,110.f,pts[0].X,110.f);
            path.CloseFigure();SolidBrush b(color(tone));g.FillPath(&b,&path);
        };
        PointF distant[]={{-10,98},{26,94},{38,60},{72,66},{100,72},{109,50},{135,55},{157,57},{161,44},{187,48}};
        hill(mix(haze,land,23),distant,10);
        PointF far2[]={{8,97},{22,87},{40,66},{58,72},{83,79},{93,58},{123,64},{149,70},{160,49},{188,49}};
        hill(mix(haze,land,38),far2,10);
        PointF far3[]={{9,98},{33,80},{55,73},{81,78},{104,81},{123,65},{144,65},{165,66},{179,53},{189,56}};
        hill(mix(haze,land,53),far3,10);
        Ink lake=night?0x415474:mix(0xffffff,land,24);
        a.round(12,80,177,34,14,lake);
        a.line(88,82,125,82,haze,1.3f,219);a.line(99,85,114,85,haze,1.6f,230);
        a.line(83,89,102,89,haze,1.2f,227);a.line(115,91,126,91,haze,1.1f,219);
        a.line(64,94,91,94,haze,1.15f,190);a.line(110,97,121,97,haze,1.3f,197);
        auto fir=[&](float x,float y,float r,Ink c) {
            PointF p[]={{x,y-r},{x-r*.21f,y-r*.53f},{x-r*.11f,y-r*.55f},{x-r*.27f,y-r*.27f},
             {x-r*.15f,y-r*.29f},{x-r*.33f,y},{x+r*.33f,y},{x+r*.15f,y-r*.29f},{x+r*.27f,y-r*.27f},
             {x+r*.11f,y-r*.55f},{x+r*.21f,y-r*.53f}};
            SolidBrush b(color(c));g.FillPolygon(&b,p,11);
        };
        Ink mid=mix(haze,land,74);
        PointF midRight[]={{100,102},{130,81},{134,78},{147,77},{161,76},{172,63},{188,62}};
        hill(mid,midRight,7);
        fir(142,80,10,mid);fir(149,80,17,mid);fir(155,79,12,mid);fir(166,76,14,mid);
        Ink left=mix(lake,land,38);
        PointF nearLeft[]={{-39,107},{-7,100},{8,82},{33,82},{63,82},{74,99},{117,105}};
        hill(left,nearLeft,7);
        fir(44,88,13,left);fir(37,88,19,left);fir(30,89,10,left);
        PointF nearRight[]={{79,105},{110,93},{130,99},{149,86},{169,75},{175,76},{192,73}};
        hill(land,nearRight,7);
        fir(151,90,15,land);fir(159,88,23,land);fir(171,84,32,land);fir(181,83,19,land);
        PointF front[]={{-75,106},{-11,106},{-5,87},{24,91},{45,93},{45,98},{80,105}};
        hill(mix(lake,land,70),front,7);
    }
    g.Restore(st);
}
static void emptyArt(Art& a,float x,float y,bool allDone){
    auto& g=a.g;auto st=g.Save();
    g.TranslateTransform(x,y);
    Ink accent=pal.accent;
    if(allDone) {
        a.disk(0,-1,27,pal.hover); a.disk(0,-1,20,pal.light);
        a.check(0,-1,2.2f,accent);
        a.sparkle(28,-19,6,pal.gold);a.sparkle(-30,7,4,accent);a.sparkle(-24,-23,3,pal.gold);
    }else{
        Pen trail(color(mix(pal.bg,accent,48)),1.4f);
        float pattern[2]={2.1f,3.6f};trail.SetDashPattern(pattern,2);
        trail.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        PointF loop[]={{-66,11},{-47,25},{-28,20},{-32,8},{-36,-5},{-53,13},{-36,23},{-26,29},{-13,22},{-4,11}};
        g.DrawBeziers(&trail,loop,10);
        auto paper=[&](PointF a,PointF b,PointF c,Ink col){
            SolidBrush brush(color(col));PointF points[]={a,b,c};g.FillPolygon(&brush,points,3);
        };
        PointF tip(35,-26),p(-8,2),q(-6,20);
        paper({-31,-7},p,tip,mix(pal.bg,accent,25));
        paper(p,q,tip,mix(pal.bg,accent,75));
        paper({3,9},q,{-2,7},mix(pal.fg,accent,80));
        paper({-2,7},{15,20},tip,mix(pal.bg,accent,47));
        a.sparkle(-22,-21,5.5f,pal.gold);a.sparkle(41,5,4.7f,mix(pal.bg,accent,58));
        a.disk(47,-11,1.8f,pal.gold);a.disk(-40,-13,1.9f,mix(pal.bg,accent,45));
    }
    g.Restore(st);
}
