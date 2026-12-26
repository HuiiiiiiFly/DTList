#pragma once
// All state changes happen on the UI thread. Only a single instance writes the files.
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <wchar.h>
#include <strsafe.h>
using U64 = unsigned long long;
static constexpr int MaxText = 512;
static constexpr DWORD MaxFile = 32 * 1024 * 1024;
static wchar_t folder[MAX_PATH], primary[MAX_PATH], backup[MAX_PATH], config[MAX_PATH], tempFile[MAX_PATH];
static bool testMode;
static int today;
static int dateOf(const SYSTEMTIME& s) { return s.wYear*10000+s.wMonth*100+s.wDay; }
static U64 nowTicks() {
    FILETIME f; GetSystemTimeAsFileTime(&f);
    return ((U64)f.dwHighDateTime<<32)|f.dwLowDateTime;
}
static int low(int a,int b){return a<b?a:b;}
static int high(int a,int b){return a>b?a:b;}
static int clamp(int x,int a,int b){return low(high(x,a),b);}
static void errorBox(HWND h,const wchar_t* msg) {
    MessageBoxW(h,msg,L"DT清单",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
}
static void* resizeBlock(void* p,size_t n) {
    void* mem=realloc(p,n);
    if(!mem) { errorBox(nullptr,L"可用内存不足。请重新打开 DT清单，已保存的任务仍在本地。"); ExitProcess(2); }
    return mem;
}
template<typename T> struct Array {
    T* data; int n,cap;
    void reserve(int count) {
        if(count<=cap) return;
        cap=high(8,high(count,cap+cap/2));
        data=(T*)resizeBlock(data,sizeof(T)*cap);
    }
    void add(const T& a){reserve(n+1);data[n++]=a;}
    void insert(int i,const T& a){reserve(n+1);memmove(data+i+1,data+i,(n-i)*sizeof(T));n++;data[i]=a;}
    void remove(int i){--n;memmove(data+i,data+i+1,(n-i)*sizeof(T));}
    T& operator[](int i){return data[i];}
    void dispose(){free(data);data=nullptr;n=cap=0;}
};
// IDs are persisted in appearance.ini. Keep the original custom slot intact.
static constexpr int NightTheme=5,CustomTheme=6,MinimalTheme=7;
struct Pref {
    int w,h,x,y,anchor,top,theme,custom,font,fold,compact;
};
static Pref prefs;
static wchar_t replicaDir[MAX_PATH],replicaTasks[MAX_PATH],replicaPrefs[MAX_PATH];
static wchar_t oldConfig[MAX_PATH],pendingConfig[MAX_PATH];
static bool prefsDirty,haveData,replicaWarning;
static bool isDir(const wchar_t* path) {
    DWORD at=GetFileAttributesW(path);
    return at!=INVALID_FILE_ATTRIBUTES && (at&FILE_ATTRIBUTE_DIRECTORY);
}
static bool ensureDir(const wchar_t* path) {
    return isDir(path)||CreateDirectoryW(path,nullptr);
}
static bool fileThere(const wchar_t* path) {
    return GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES;
}
static bool initLocation() {
    wchar_t base[MAX_PATH],alternate[MAX_PATH];
    if(testMode) {
        if(!GetModuleFileNameW(nullptr,base,MAX_PATH))return false;
        wchar_t* slash=wcsrchr(base,L'\\');if(!slash)return false;*slash=0;
        StringCchCopyW(alternate,MAX_PATH,base);
    } else {
        if(FAILED(SHGetFolderPathW(nullptr,CSIDL_LOCAL_APPDATA|CSIDL_FLAG_CREATE,nullptr,0,base)))return false;
        // Stay local. Do not send the second copy to a redirected Documents library.
        wchar_t profile[MAX_PATH],plainDocs[MAX_PATH];
        bool localDocs=SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROFILE,nullptr,0,profile)) &&
            SUCCEEDED(StringCchPrintfW(plainDocs,MAX_PATH,L"%s\\Documents",profile)) &&
            SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PERSONAL,nullptr,0,alternate)) &&
            !_wcsicmp(plainDocs,alternate) && isDir(alternate) &&
            !(GetFileAttributesW(alternate)&FILE_ATTRIBUTE_REPARSE_POINT);
        if(!localDocs) {
            if(FAILED(StringCchPrintfW(alternate,MAX_PATH,L"%s\\Programs",base))||!ensureDir(alternate))return false;
        }
    }
    if(wcslen(base)>MAX_PATH-74||wcslen(alternate)>MAX_PATH-74)return false;
    StringCchPrintfW(folder,MAX_PATH,L"%s\\%s",base,testMode?L"test-data":L"DTList");
    StringCchPrintfW(replicaDir,MAX_PATH,L"%s\\%s",alternate,testMode?L"test-backup":L"DT清单备份");
    if(!ensureDir(folder))return false;
    StringCchPrintfW(primary,MAX_PATH,L"%s\\tasks.tsv",folder);
    StringCchPrintfW(backup,MAX_PATH,L"%s\\tasks.bak",folder);
    StringCchPrintfW(tempFile,MAX_PATH,L"%s\\tasks.tmp",folder);
    StringCchPrintfW(config,MAX_PATH,L"%s\\appearance.ini",folder);
    StringCchPrintfW(oldConfig,MAX_PATH,L"%s\\appearance.bak",folder);
    StringCchPrintfW(pendingConfig,MAX_PATH,L"%s\\appearance.tmp",folder);
    StringCchPrintfW(replicaTasks,MAX_PATH,L"%s\\tasks.tsv",replicaDir);
    StringCchPrintfW(replicaPrefs,MAX_PATH,L"%s\\appearance.ini",replicaDir);
    return true;
}
// Accept both the original profile API format and the new atomic writer's format.
// Reject incomplete files rather than defaulting just some fields and saving over them.
static bool parsePreferences(char* buf){
    if(strncmp(buf,"[Widget]",8))return false;
    Pref p={};
    struct Entry{const char* key;int* value;int lo,hi;};
    Entry fields[]={
        {"Width",&p.w,270,2500},{"Height",&p.h,250,2500},
        {"X",&p.x,-100000,100000},{"Y",&p.y,-100000,100000},
        {"Dock",&p.anchor,0,1},{"Topmost",&p.top,0,1},{"Theme",&p.theme,0,MinimalTheme},
        {"Accent",&p.custom,0,0xffffff},{"Font",&p.font,0,2},
        {"Fold",&p.fold,0,1},{"Compact",&p.compact,0,1}
    };
    int found=0;
    char* tail=nullptr;
    char* line=strtok_s(buf,"\r\n",&tail);
    if(!line||strcmp(line,"[Widget]"))return false;
    while((line=strtok_s(nullptr,"\r\n",&tail))) {
        char* eq=strchr(line,'=');
        if(!eq)continue;
        *eq++=0;
        for(auto& f:fields){
            if(_stricmp(line,f.key))continue;
            char* end=nullptr;long x=strtol(eq,&end,10);
            if(!f.value||end==eq||*end)return false;
            *f.value=clamp((int)x,f.lo,f.hi);f.value=nullptr;found++;break;
        }
    }
    if(found!=(int)(sizeof(fields)/sizeof(fields[0])))return false;
    prefs=p;return true;
}
struct Task {
    int id,created,day,star;
    U64 stamp;
    wchar_t text[1];
};
static Array<Task*> tasks;
static int nextId=1;
static Task* makeTask(int id,int created,int day,int star,U64 stamp,const wchar_t* s) {
    auto t=(Task*)resizeBlock(nullptr,sizeof(Task)+sizeof(wchar_t)*wcslen(s));
    t->id=id; t->created=created; t->day=day; t->star=star; t->stamp=stamp;
    wcscpy(t->text,s); return t;
}
static Task* duplicate(const Task* t,const wchar_t* s=nullptr) {
    return makeTask(t->id,t->created,t->day,t->star,t->stamp,s?s:t->text);
}
static int findId(int id){for(int i=0;i<tasks.n;i++) if(tasks[i]->id==id) return i;return -1;}
static Task* task(int id){int i=findId(id);return i<0?nullptr:tasks[i];}
static void clearTasks(){for(int i=0;i<tasks.n;i++) free(tasks[i]);tasks.n=0;nextId=1;}
static wchar_t* normalize(wchar_t* buf) {
    while(*buf && *buf<=32) ++buf;
    auto len=wcslen(buf);
    while(len && buf[len-1]<=32) buf[--len]=0;
    for(auto p=buf;*p;p++) if(*p<=31) *p=L' ';
    return buf;
}
struct Bytes: Array<char> {
    void put(const char* s) {
        int len=(int)strlen(s); reserve(n+len+1); memcpy(data+n,s,len); n+=len; data[n]=0;
    }
    bool utf8(const wchar_t* s) {
        int len=(int)wcslen(s);
        if(!len) return true;
        reserve(n+len*4+1);
        int k=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,s,len,data+n,cap-n,nullptr,nullptr);
        n+=k; data[n]=0;return k>0;
    }
    bool write(const wchar_t* path) {
        HANDLE f=CreateFileW(path,GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(f==INVALID_HANDLE_VALUE) return false;
        DWORD wr=0;
        bool ok=WriteFile(f,data,n,&wr,nullptr) && wr==(DWORD)n && FlushFileBuffers(f);
        CloseHandle(f);return ok;
    }
};
// A previous local version and an independent copy of the latest commit serve
// different purposes. Never replace either of them with an unvalidated file.
static bool replacePath(const wchar_t* stage,const wchar_t* dst) {
    return !!MoveFileExW(stage,dst,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
static bool copyAtomic(const wchar_t* src,const wchar_t* dst) {
    wchar_t next[MAX_PATH];
    if(FAILED(StringCchPrintfW(next,MAX_PATH,L"%s.next",dst)))return false;
    if(!CopyFileW(src,next,FALSE))return false;
    HANDLE h=CreateFileW(next,GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(h==INVALID_HANDLE_VALUE)return false;
    bool ok=!!FlushFileBuffers(h);CloseHandle(h);
    return ok&&replacePath(next,dst);
}
static void syncReplica(const wchar_t* src,const wchar_t* dst,bool quiet=false){
    if(ensureDir(replicaDir)&&copyAtomic(src,dst))return;
    if(!quiet&&!replicaWarning){
        replicaWarning=true;
        errorBox(nullptr,L"主文件已保存，但未能更新独立备份。请检查“DT清单备份”文件夹的权限和剩余空间。");
    }
}
static bool commitFile(Bytes& data,bool settings,bool quiet=false) {
    auto current=settings?config:primary;
    auto previous=settings?oldConfig:backup;
    auto temp=settings?pendingConfig:tempFile;
    auto mirror=settings?replicaPrefs:replicaTasks;
    if(!ensureDir(folder)||!data.write(temp))return false;
    bool exists=fileThere(current);
    if(exists&&!copyAtomic(current,previous))return false;
    if(!replacePath(temp,current))return false;
    if(!exists&&!fileThere(previous))copyAtomic(current,previous);
    syncReplica(current,mirror,quiet);return true;
}
static bool writePrefs(bool quiet=false) {
    char ini[512];
    StringCchPrintfA(ini,512,
        "[Widget]\r\nWidth=%d\r\nHeight=%d\r\nX=%d\r\nY=%d\r\nDock=%d\r\nTopmost=%d\r\n"
        "Theme=%d\r\nAccent=%d\r\nFont=%d\r\nFold=%d\r\nCompact=%d\r\n",
        prefs.w,prefs.h,prefs.x,prefs.y,prefs.anchor,prefs.top,prefs.theme,
        prefs.custom,prefs.font,prefs.fold,prefs.compact);
    Bytes data={};data.put(ini);
    prefsDirty=!commitFile(data,true,quiet);data.dispose();
    if(prefsDirty&&!quiet)errorBox(nullptr,L"本次外观调整尚未写入磁盘。请检查数据文件夹的权限和剩余空间。");
    return !prefsDirty;
}
static const char* signature="\xef\xbb\xbf" "DTList\t1\r\n";
static bool saveData(bool quiet=false) {
    Bytes b={};b.put(signature);
    char meta[150];
    for(int i=0;i<tasks.n;i++) {
        Task* t=tasks[i];
        StringCchPrintfA(meta,150,"%d\t%d\t%d\t%d\t%llu\t",t->id,t->created,t->day,t->star,t->stamp);
        b.put(meta);
        if(!b.utf8(t->text)) {b.dispose();return false;}
        b.put("\r\n");
    }
    StringCchPrintfA(meta,150,"END\t%d\r\n",tasks.n);b.put(meta);
    bool ok=b.n<=(int)MaxFile&&commitFile(b,false,quiet);
    if(ok)haveData=true;
    b.dispose();return ok;
}
static bool parseFile(char* data) {
    if(strncmp(data,signature,strlen(signature))) return false;
    char* p=data+strlen(signature);
    while(*p) {
        auto e=strstr(p,"\r\n"); if(!e) return false;
        *e=0;
        if(!strncmp(p,"END\t",4)) {
            char end[40];StringCchPrintfA(end,40,"END\t%d",tasks.n);
            return !strcmp(p,end) && e[2]==0;
        }
        U64 v[5];
        for(int i=0;i<5;i++) {
            if(*p<'0'||*p>'9')return false;
            char* after;
            v[i]=strtoull(p,&after,10);
            if(*after!='\t'||(i<4 && v[i]>=2147483646ULL))return false;
            p=after+1;
        }
        if(!v[0]||!v[1]||v[3]>1||!p[0]||strpbrk(p,"\t\r\n"))return false;
        wchar_t s[MaxText+1];
        if(!MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,p,-1,s,MaxText+1)) return false;
        int id=(int)v[0];
        tasks.add(makeTask(id,(int)v[1],(int)v[2],(int)v[3],v[4],s));
        nextId=high(nextId,id+1);p=e+2;
    }
    return false;
}
enum class StatusFile { Absent, Valid, Damaged, Inaccessible };
static StatusFile readDocument(const wchar_t* path,bool settings) {
    HANDLE f=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
    if(f==INVALID_HANDLE_VALUE) {
        DWORD e=GetLastError();
        return (e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND)?StatusFile::Absent:StatusFile::Inaccessible;
    }
    DWORD n=GetFileSize(f,nullptr),rd=0;
    if(n<10||n>(settings?8192:MaxFile)){CloseHandle(f);return StatusFile::Damaged;}
    char* data=(char*)resizeBlock(nullptr,n+1);data[n]=0;
    bool ok=ReadFile(f,data,n,&rd,nullptr)&&rd==n;CloseHandle(f);
    if(!ok){free(data);return StatusFile::Inaccessible;}
    ok=!memchr(data,0,n)&&(settings?parsePreferences(data):parseFile(data));
    free(data);
    if(!ok&&!settings)clearTasks();
    return ok?StatusFile::Valid:StatusFile::Damaged;
}
static bool loadDocument(bool settings) {
    const wchar_t* paths[]={settings?config:primary,settings?replicaPrefs:replicaTasks,
                            settings?oldConfig:backup,settings?pendingConfig:tempFile};
    auto mainState=readDocument(paths[0],settings);
    if(mainState==StatusFile::Inaccessible)return false;
    if(mainState==StatusFile::Valid){
        syncReplica(paths[0],paths[1]);
        if(!fileThere(paths[2]))copyAtomic(paths[0],paths[2]);
        if(!settings)haveData=true;
        return true;
    }
    bool hadFiles=mainState!=StatusFile::Absent;
    for(int i=1;i<4;i++) {
        auto state=readDocument(paths[i],settings);
        if(state==StatusFile::Absent)continue;
        hadFiles=true;
        if(state==StatusFile::Inaccessible)return false;
        if(state!=StatusFile::Valid)continue;
        if(mainState==StatusFile::Damaged){
            wchar_t preserved[MAX_PATH];
            StringCchPrintfW(preserved,MAX_PATH,L"%s\\damaged-%llu.%s",folder,nowTicks(),settings?L"ini":L"tsv");
            if(!MoveFileW(paths[0],preserved))return false;
        }
        if(!copyAtomic(paths[i],paths[0]))return false;
        if(i!=1)syncReplica(paths[0],paths[1]);
        if(!fileThere(paths[2]))copyAtomic(paths[0],paths[2]);
        if(!settings)haveData=true;
        if(i!=1)errorBox(nullptr,settings?L"已从上一个可用版本恢复外观设置。请核对最近一次调整。":
            L"已从上一个可用版本恢复清单。请核对最近一次修改。");
        return true;
    }
    // No usable version must never be mistaken for an empty first run.
    if(hadFiles)return false;
    if(settings){
        prefs={340,464,0,0,1,0,0,0x217E6C,1,0,0};
        return writePrefs(true);
    }
    return true;
}
static bool loadPreferences(){return loadDocument(true);}
static bool loadData(){return loadDocument(false);}
static void ensureSaved(){
    // Changes are already durable. Recreate missing files if a folder disappeared
    // during the session, without rotating a good backup at every normal exit.
    if(prefsDirty||!fileThere(config)||!fileThere(replicaPrefs))writePrefs(true);
    if(haveData&&(!fileThere(primary)||!fileThere(replicaTasks)))saveData(true);
}
// A change replaces one record and may also move it. Retain the inverse operation
// for undo. If the disk write fails, restore the previous in-memory list as well.
struct Change {int id,index;Task* before;};
static Change undoChange;
static bool commit(HWND h,int id,Task* replacement,int pos,bool undo=false) {
    int oldIndex=findId(id);
    Task* old=oldIndex<0?nullptr:tasks[oldIndex];
    if(old)tasks.remove(oldIndex);
    int dest=clamp(pos,0,tasks.n);
    if(replacement)tasks.insert(dest,replacement);
    if(!saveData()) {
        if(replacement)tasks.remove(dest);
        if(old)tasks.insert(oldIndex,old);
        if(!undo)free(replacement);
        errorBox(h,L"这次修改未能写入，已恢复原清单。请检查剩余磁盘空间和数据文件夹的写入权限。");return false;
    }
    if(undo) {free(old);undoChange={};}
    else {free(undoChange.before);undoChange={id,oldIndex,old};}
    return true;
}
static bool undoLast(HWND h) {
    auto u=undoChange;
    return u.id && commit(h,u.id,u.before,u.index,true);
}
static void exportText(HWND h) {
    wchar_t path[MAX_PATH];StringCchPrintfW(path,MAX_PATH,L"DT清单-%d.txt",today);
    OPENFILENAMEW dialog={};dialog.lStructSize=sizeof(dialog);dialog.hwndOwner=h;
    dialog.lpstrFile=path;dialog.nMaxFile=MAX_PATH;dialog.lpstrDefExt=L"txt";
    dialog.lpstrTitle=L"导出全部任务";dialog.lpstrFilter=L"文本文件 (*.txt)\0*.txt\0\0";
    dialog.Flags=OFN_OVERWRITEPROMPT|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
    if(!GetSaveFileNameW(&dialog))return;
    const wchar_t* reserved[]={primary,backup,config,tempFile,oldConfig,pendingConfig,replicaTasks,replicaPrefs};
    for(const wchar_t* f:reserved)if(!_wcsicmp(path,f)){
        errorBox(h,L"请选择数据文件以外的导出位置。");return;
    }
    Bytes b={};b.put("\xef\xbb\xbf");b.utf8(L"DT清单\r\n");
    for(int pass=0;pass<2;pass++){
        b.utf8(pass?L"\r\n已完成\r\n":L"\r\n待办\r\n");
        for(int i=0;i<tasks.n;i++){
            Task* t=tasks[i];if(!!t->day!=pass)continue;
            b.put(pass?"[x] ":"[ ] ");if(t->star)b.utf8(L"★ ");
            b.utf8(t->text);
            if(t->day) {
                char date[30];StringCchPrintfA(date,30,"  (%04d-%02d-%02d)",t->day/10000,t->day/100%100,t->day%100);
                b.put(date);
            }
            b.put("\r\n");
        }
    }
    if(!b.write(path))errorBox(h,L"导出失败，请选择可写入的文件夹。");
    b.dispose();
}
