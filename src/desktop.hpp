#pragma once
#ifdef _WIN32
#include <winsock2.h>
#include <windows.h>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")

namespace yns_ui {
using PanelAction=Outcome<str>(*)(const str&,const std::vector<str>&);
using Action=Outcome<str>(*)(const str&,const str&,const str&);
static std::wstring wide(const str& s){
    auto n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    std::wstring out(n,L' ');
    if(n)MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),n);
    return out;
}
static str text(HWND edit){
    wchar_t buf[512]{};
    int count=GetWindowTextW(edit,buf,512);
    int n=WideCharToMultiByte(CP_UTF8,0,buf,count,nullptr,0,nullptr,nullptr);
    str out(n,' ');
    if(n)WideCharToMultiByte(CP_UTF8,0,buf,count,out.data(),n,nullptr,nullptr);
    return out;
}
struct Form {
    Action action;
    HWND left{},right{},output{};
    PanelAction panel=nullptr;
    std::vector<HWND> inputs;
    std::vector<str> actions;
    HBRUSH background=CreateSolidBrush(RGB(19,29,44));
    HFONT font=CreateFontW(-19,0,0,0,400,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Consolas");
    ~Form(){DeleteObject(font);DeleteObject(background);}
    void send(int id){
        std::vector<str> values;
        for(auto field:inputs)values.push_back(text(field));
        auto answer=panel?panel(id?actions.at(id-1):"open",values):
            action(id==1?"add":id==2?"export":"list",text(left),text(right));
        if(!good(answer)){
            MessageBoxW(GetParent(left),wide(std::get<1>(answer)).c_str(),L"Check input",MB_OK|MB_ICONWARNING);
            return;
        }
        auto body=wide(contents(answer));
        std::wstring lines;
        for(auto c:body){if(c==L'\n')lines+=L'\r';lines+=c;}
        SetWindowTextW(output,lines.c_str());
        if(!panel&&id==1){SetWindowTextW(left,L"");SetWindowTextW(right,L"");SetFocus(left);}
    }
};
static LRESULT CALLBACK window(HWND h,UINT msg,WPARAM w,LPARAM l){
    auto f=reinterpret_cast<Form*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(msg==WM_NCCREATE){
        f=static_cast<Form*>(reinterpret_cast<CREATESTRUCTW*>(l)->lpCreateParams);
        SetWindowLongPtrW(h,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(f));
    }
    if(f){
        if(msg==WM_COMMAND&&HIWORD(w)==BN_CLICKED&&LOWORD(w)>=1&&LOWORD(w)<=(f->panel?f->actions.size():3)){
            f->send(LOWORD(w));return 0;
        }
        if(msg==WM_ERASEBKGND){
            RECT rect;GetClientRect(h,&rect);FillRect(reinterpret_cast<HDC>(w),&rect,f->background);return 1;
        }
        if(msg==WM_CTLCOLORSTATIC||msg==WM_CTLCOLOREDIT){
            auto dc=reinterpret_cast<HDC>(w);
            SetTextColor(dc,RGB(108,244,197));SetBkColor(dc,RGB(19,29,44));
            return reinterpret_cast<LRESULT>(f->background);
        }
    }
    return DefWindowProcW(h,msg,w,l);
}
}
static Outcome<u64> yns_open_form(const str& title,const str& first,const str& second,yns_ui::Action action,
        const std::vector<str>& labels,const std::vector<str>& actions,yns_ui::PanelAction panel){
    if(panel){
        if(labels.empty()||labels.size()>6||actions.empty()||actions.size()>5)
            return failure<u64>("Expected 1..6 fields and 1..5 buttons");
        std::set<str> names{"open"};
        for(auto& label:actions)if(label.empty()||!names.insert(label).second)
            return failure<u64>("Expected unique nonempty actions other than open");
    }
    using namespace yns_ui;
    auto instance=GetModuleHandleW(nullptr);
    WNDCLASSW wc{};
    wc.hInstance=instance;wc.lpfnWndProc=window;wc.lpszClassName=L"YnsForm3";
    wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return failure<u64>("Cannot register form");
    Form f{action};f.panel=panel;f.actions=actions;
    auto h=CreateWindowW(wc.lpszClassName,wide(title).c_str(),WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,
        CW_USEDEFAULT,CW_USEDEFAULT,750,550,nullptr,nullptr,instance,&f);
    if(!h)return failure<u64>("Cannot open form");
    auto control=[&](LPCWSTR type,const str& label,int x,int y,int width,int height,int id,DWORD flags){
        auto child=CreateWindowW(type,wide(label).c_str(),WS_VISIBLE|WS_CHILD|flags,x,y,width,height,h,
            reinterpret_cast<HMENU>(INT_PTR(id)),instance,nullptr);
        SendMessageW(child,WM_SETFONT,reinterpret_cast<WPARAM>(f.font),TRUE);
        return child;
    };
    if(panel){
        int y=18;
        for(size_t i=0;i<labels.size();++i){
            control(L"STATIC",labels[i],24,y+4,190,26,0,0);
            auto field=control(L"EDIT","",220,y,490,30,20+int(i),WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL);
            SendMessageW(field,EM_SETLIMITTEXT,255,0);
            f.inputs.push_back(field);
            y+=40;
        }
        f.left=f.inputs.front();
        int width=688/int(actions.size());
        for(size_t i=0;i<actions.size();++i)
            control(L"BUTTON",actions[i],24+width*int(i),y,width-6,34,1+int(i),WS_TABSTOP);
        y+=52;
        f.output=control(L"EDIT","",24,y,688,480-y,12,ES_READONLY|ES_MULTILINE|WS_VSCROLL);
    }else{
    control(L"STATIC",first,24,20,250,26,0,0);
    control(L"STATIC",second,286,20,180,26,0,0);
    f.left=control(L"EDIT","",24,52,248,32,10,WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL);
    f.right=control(L"EDIT","",286,52,145,32,11,WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL);
    for(auto field:{f.left,f.right})SendMessageW(field,EM_SETLIMITTEXT,255,0);
    control(L"BUTTON","Add",445,51,76,34,1,WS_TABSTOP);
    control(L"BUTTON","Export",530,51,86,34,2,WS_TABSTOP);
    control(L"BUTTON","Refresh",624,51,88,34,3,WS_TABSTOP);
    f.output=control(L"EDIT","",24,110,688,370,12,ES_READONLY|ES_MULTILINE|WS_VSCROLL);
    }
    ShowWindow(h,SW_SHOW);f.send(panel?0:3);SetFocus(f.left);
    MSG msg{};
    while(IsWindow(h)&&GetMessageW(&msg,nullptr,0,0)>0){
        if(!IsDialogMessageW(h,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(IsWindow(h))DestroyWindow(h);
    return success(u64(0));
}
static Outcome<u64> lib_desktop_form(const str& title,const str& first,const str& second,yns_ui::Action handler){
    return yns_open_form(title,first,second,handler,{},{},nullptr);
}
static Outcome<u64> lib_desktop_form(const str& title,const std::vector<str>& labels,
        const std::vector<str>& actions,yns_ui::PanelAction handler){
    return yns_open_form(title,"","",nullptr,labels,actions,handler);
}
#else
#error "desktop_form requires Windows"
#endif
