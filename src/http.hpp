#ifndef _WIN32
#error "The HTTP client currently requires Windows"
#endif
#include <windows.h>
#include <winhttp.h>
#pragma comment(lib,"winhttp.lib")
struct InternetHandle {
    HINTERNET value;
    ~InternetHandle(){if(value) WinHttpCloseHandle(value);}
};
static void lib_mock_http(const str& method,const str& url,const str& body){
    if(!active_files)panic("mock_http requires provide MemFs");
    std::lock_guard<std::mutex> lock(active_files->guard);
    active_files->http[{method,url}]=body;
}
static Outcome<str> request_http(const str& url,const wchar_t* verb,const str& body){
    if(active_files){
        std::lock_guard<std::mutex> lock(active_files->guard);
        auto it=active_files->http.find({verb[0]==L'G'?"GET":"POST",url});
        if(it==active_files->http.end())return failure<str>("No HTTP fixture");
        return success(it->second);
    }
    int n=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,url.data(),int(url.size()),nullptr,0);
    if(!n || url.find(char(0))!=str::npos) return failure<str>("Invalid URL");
    std::wstring wide(n,L' ');
    MultiByteToWideChar(CP_UTF8,0,url.data(),int(url.size()),wide.data(),n);
    URL_COMPONENTS parts{};
    parts.dwStructSize=sizeof(parts);
    parts.dwSchemeLength=parts.dwHostNameLength=parts.dwUrlPathLength=parts.dwExtraInfoLength=DWORD(-1);
    if(!WinHttpCrackUrl(wide.c_str(),n,0,&parts)) return failure<str>("Expected HTTP or HTTPS URL");
    std::wstring host(parts.lpszHostName,parts.dwHostNameLength);
    std::wstring path=parts.dwUrlPathLength?std::wstring(parts.lpszUrlPath,parts.dwUrlPathLength):L"/";
    if(parts.dwExtraInfoLength) path.append(parts.lpszExtraInfo,parts.dwExtraInfoLength);
    InternetHandle session{WinHttpOpen(L"YNS/0.4",WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,nullptr,nullptr,0)};
    if(!session.value) return failure<str>("WinHTTP unavailable");
    WinHttpSetTimeouts(session.value,5000,5000,10000,10000);
    InternetHandle connection{WinHttpConnect(session.value,host.c_str(),parts.nPort,0)};
    if(!connection.value) return failure<str>("Connection failed");
    InternetHandle request{WinHttpOpenRequest(connection.value,verb,path.c_str(),nullptr,nullptr,nullptr,
        parts.nScheme==INTERNET_SCHEME_HTTPS?WINHTTP_FLAG_SECURE:0)};
    if(!request.value || body.size()>MAXDWORD) return failure<str>("Invalid request");
    DWORD size=DWORD(body.size());
    if(!WinHttpSendRequest(request.value,nullptr,0,size?const_cast<char*>(body.data()):nullptr,size,size,0)
       || !WinHttpReceiveResponse(request.value,nullptr)) return failure<str>("HTTP request failed");
    DWORD status=0,len=sizeof(status);
    if(!WinHttpQueryHeaders(request.value,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&len,nullptr))
        return failure<str>("No HTTP status");
    if(status<200||status>=300) return failure<str>("HTTP "+std::to_string(status));
    str out;
    char buf[8192];
    for(;;){
        DWORD bytes=0;
        if(!WinHttpReadData(request.value,buf,sizeof(buf),&bytes)) return failure<str>("Read error");
        if(!bytes) return success(std::move(out));
        if(out.size()+bytes>16777216) return failure<str>("Response exceeds 16 MiB");
        out.append(buf,bytes);
    }
}
static Outcome<str> lib_http_get(const str& url){return request_http(url,L"GET","");}
static Outcome<str> lib_http_post(const str& url,const str& body){return request_http(url,L"POST",body);}
