#pragma once
#define WIN32_LEAN_AND_ME
#define NOMINMAX
#include <windows.h>
#include "front.hpp"

namespace yns {
// The integer backend uses a private stack convention. Only the three
// imported API calls need the Win64 alignment and shadow space rules.
struct Win64 {
    vector<unsigned char> code;
    map<string,size_t> labels;
    vector<pair<size_t,string>> fixups;
    void bytes(initializer_list<unsigned char> x){code.insert(code.end(),x);}
    void word(uint32_t n){for(int i=0;i<4;i++)code.push_back((n>>(8*i))&255);}
    void label(const string& s){if(!labels.emplace(s,code.size()).second)throw logic_error("duplicate label");}
    void ref(string name){fixups.emplace_back(code.size(),name);word(0);}
    void jump(string name){bytes({0xe9});ref(name);}
    void call(string name){bytes({0xe8});ref(name);}
    void api(string name){bytes({0xff,0x15});ref(name);}
    void readDecimal(){
        // Parse one bounded, whitespace-trimmed decimal from standard input.
        // Locals after Win64 shadow space hold remaining bytes, accumulator,
        // byte, bytes read, parser state (leading, number, trailing), handle.
        label("decimal");
        bytes({0x55,0x48,0x89,0xe5,0x48,0x83,0xe4,0xf0,0x48,0x83,0xec,0x60,
               0x48,0x89,0x44,0x24,40,0x31,0xc0,0x48,0x89,0x44,0x24,48,
               0x89,0x44,0x24,64,0xb9,0xf6,0xff,0xff,0xff});
        api("GetStdHandle");bytes({0x48,0x89,0x44,0x24,72});
        label("read");
        bytes({0x48,0x8b,0x4c,0x24,72,0x48,0x8d,0x54,0x24,56,
               0x41,0xb8,1,0,0,0,0x4c,0x8d,0x4c,0x24,60,
               0x48,0xc7,0x44,0x24,32,0,0,0,0,0xc7,0x44,0x24,60,0,0,0,0});
        api("ReadFile");bytes({0x83,0x7c,0x24,60,0,0x0f,0x84});ref("done");
        bytes({0x48,0x83,0x6c,0x24,40,1,0x0f,0x82});ref("failure");
        bytes({0x44,0x0f,0xb6,0x44,0x24,56});
        for(auto ch:{9,10,13,32}){bytes({0x41,0x83,0xf8,(unsigned char)ch,0x0f,0x84});ref("space");}
        bytes({0x83,0x7c,0x24,64,2,0x0f,0x84});ref("failure");
        bytes({0x41,0x83,0xe8,48,0x41,0x83,0xf8,9,0x0f,0x87});ref("failure");
        bytes({0xc7,0x44,0x24,64,1,0,0,0,0x48,0x8b,0x44,0x24,48,
               0xb9,10,0,0,0,0x48,0xf7,0xe1,0x0f,0x80});ref("failure");
        bytes({0x4c,0x01,0xc0,0x0f,0x82});ref("failure");
        bytes({0x48,0x89,0x44,0x24,48});jump("read");
        label("space");bytes({0x83,0x7c,0x24,64,0,0x0f,0x84});ref("read");
        bytes({0xc7,0x44,0x24,64,2,0,0,0});jump("read");
        label("done");bytes({0x83,0x7c,0x24,64,0,0x0f,0x84});ref("failure");
        bytes({0x48,0x8b,0x44,0x24,48,0xc9,0xc3});
    }
    void runtime(){
        readDecimal();
        label("failure");bytes({0xb9,1,0,0,0});jump("exit");
        label("success");bytes({0x31,0xc9});
        label("exit");bytes({0x48,0x83,0xe4,0xf0,0x48,0x83,0xec,0x20});api("ExitProcess");bytes({0xcc});
        label("number");
        // rax is the unsigned value. Fill a local decimal buffer backwards.
        bytes({0x55,0x48,0x89,0xe5,0x48,0x83,0xe4,0xf0,0x48,0x83,0xec,0x60,
               0x4c,0x8d,0x44,0x24,0x50,0x41,0xc6,0x00,10,0xb9,10,0,0,0});
        label("digit");
        bytes({0x31,0xd2,0x48,0xf7,0xf1,0x80,0xc2,48,0x49,0xff,0xc8,0x41,0x88,0x10,
               0x48,0x85,0xc0,0x0f,0x85});ref("digit");
        bytes({0x4c,0x89,0xc2,0x4c,0x8d,0x44,0x24,0x51,0x49,0x29,0xd0});jump("write");
        label("text");
        bytes({0x55,0x48,0x89,0xe5,0x48,0x83,0xe4,0xf0,0x48,0x83,0xec,0x60,
               0x44,0x8b,0x00,0x48,0x8d,0x50,4});jump("write");
        label("boolean");
        bytes({0x55,0x48,0x89,0xe5,0x48,0x83,0xe4,0xf0,0x48,0x83,0xec,0x60,
               0x48,0x85,0xc0,0x0f,0x84});ref("false");
        bytes({0x48,0x8d,0x15});ref("yes");bytes({0x41,0xb8,5,0,0,0});jump("write");
        label("false");bytes({0x48,0x8d,0x15});ref("no");bytes({0x41,0xb8,6,0,0,0});
        label("write");
        // Preserve buffer and count across GetStdHandle(STD_OUTPUT_HANDLE).
        bytes({0x48,0x89,0x54,0x24,0x28,0x44,0x89,0x44,0x24,0x30,0xb9,0xf5,0xff,0xff,0xff});
        api("GetStdHandle");
        bytes({0x48,0x89,0xc1,0x48,0x8b,0x54,0x24,0x28,0x44,0x8b,0x44,0x24,0x30,
               0x4c,0x8d,0x4c,0x24,0x38,0x48,0xc7,0x44,0x24,0x20,0,0,0,0});
        api("WriteFile");bytes({0x85,0xc0,0x0f,0x84});ref("failure");bytes({0xc9,0xc3});
        label("yes");bytes({'t','r','u','e',10});label("no");bytes({'f','a','l','s','e',10});
    }
    void emit(const Function& f){
        if(f.locals>256)full(f.name);
        auto addr=[&](size_t n)->int32_t{
            if(n<f.args.size())return int32_t(16+8*(f.args.size()-n-1));
            return -8*int32_t(n-f.args.size()+1);
        };
        string prefix="fn:"+f.name.s;
        auto loc=[&](size_t k){return prefix+"."+to_string(k);};
        label(prefix);
        bytes({0x55,0x48,0x89,0xe5});
        const auto localBytes=uint32_t(8*(f.locals-f.args.size()));
        if(localBytes){bytes({0x48,0x81,0xec});word(localBytes);}
        set<size_t> targets;
        for(auto& instr:f.code)if(instr.kind=="jz"||instr.kind=="jmp")targets.insert(instr.n);
        auto finish=[&](){if(localBytes)bytes({0xc9,0xc3});else bytes({0x5d,0xc3});};
        auto returns=[&](size_t pos){
            if(pos>=f.code.size())return false;
            if(f.code[pos].kind=="jmp")pos=f.code[pos].n;
            return pos<f.code.size()&&f.code[pos].kind=="ret";
        };
        static const map<string,unsigned char> inverse={{"==",0x85},{"!=",0x84},{"<",0x83},{"<=",0x87},{">",0x86},{">=",0x82}};
        for(size_t i=0;i<f.code.size();++i){
            label(loc(i));
            auto& op=f.code[i];auto& k=op.kind;
            // Fuse instructions only within a basic block. Keep the original
            // label available when another branch can enter mid-sequence.
            auto straight=[&](size_t n){
                if(i+n>=f.code.size())return false;
                for(size_t j=1;j<=n;++j)if(targets.count(i+j))return false;
                return true;
            };
            if(k=="load"&&returns(i+1)){
                bytes({0x48,0x8b,0x85});word(addr(op.n));finish();continue;
            }
            if(k=="load"&&straight(2)){
                auto& b=f.code[i+1];auto& calc=f.code[i+2];
                bool imm=b.kind=="const"&&b.n<=INT32_MAX;
                if(straight(3)&&f.code[i+3].kind=="jz"&&inverse.count(calc.kind)&&calc.text!="str"&&(imm||b.kind=="load")){
                    bytes({0x48,0x8b,0x85});word(addr(op.n));
                    if(imm){bytes({0x48,0x3d});word(uint32_t(b.n));}
                    else {bytes({0x48,0x3b,0x85});word(addr(b.n));}
                    bytes({0x0f,inverse.at(calc.kind)});ref(loc(f.code[i+3].n));i+=3;continue;
                }
                if(imm&&(calc.kind=="+"||calc.kind=="-")){
                    bytes({0x48,0x8b,0x85});word(addr(op.n));bytes({0x48,(unsigned char)(calc.kind=="+"?5:0x2d)});word(uint32_t(b.n));
                    if(straight(3)&&f.code[i+3].kind=="store"){
                        bytes({0x48,0x89,0x85});word(addr(f.code[i+3].n));i+=3;
                    }else{bytes({0x50});i+=2;}
                    continue;
                }
            }
            if(k=="const"){bytes({0x48,0xb8});word(uint32_t(op.n));word(uint32_t(op.n>>32));bytes({0x50});}
            else if(k=="str"){
                auto literal=loc(i)+".str";
                bytes({0x48,0x8d,0x05});ref(literal);bytes({0x50});jump(loc(i+1));
                label(literal);word(uint32_t(op.text.size()+1));code.insert(code.end(),op.text.begin(),op.text.end());bytes({10});
            }
            else if(k=="read_all"&&i+2<f.code.size()&&f.code[i+1].kind=="trim"&&f.code[i+2].kind=="parse_u64"){
                bytes({0x58});call("decimal");bytes({0x50});i+=2;
            }
            else if(k=="load"){bytes({0xff,0xb5});word(addr(op.n));}
            else if(k=="store"){bytes({0x8f,0x85});word(addr(op.n));}
            else if(k=="ret"){bytes({0x58});finish();}
            else if(k=="call"){
                call("fn:"+op.text);
                if(op.n>0&&op.n<16)bytes({0x48,0x83,0xc4,(unsigned char)(op.n*8)});
                else if(op.n){bytes({0x48,0x81,0xc4});word(uint32_t(op.n*8));}
                if(op.n>256)full(f.name);
                if(results.at(op.text)!="void"){
                    if(returns(i+1))finish();
                    else if(straight(1)&&f.code[i+1].kind=="jz"){
                        bytes({0x48,0x85,0xc0,0x0f,0x84});ref(loc(f.code[i+1].n));++i;
                    }else bytes({0x50});
                }
            }else if(k=="jmp")jump(loc(op.n));
            else if(k=="jz"||k=="assert"){
                bytes({0x58,0x48,0x85,0xc0,0x0f,0x84});ref(k=="assert"?"failure":loc(op.n));
            }else if(k=="print"){
                bytes({0x58});call(op.text=="str"?"text":op.text=="bool"?"boolean":"number");
            }else if(k=="!")bytes({0x58,0x48,0x83,0xf0,1,0x50});
            else{
                bytes({0x59,0x58}); // rhs into rcx, lhs into rax
                if(op.text=="str"){
                    // Compare length-prefixed immutable strings, including the common newline.
                    bytes({0x56,0x57,0x48,0x89,0xc6,0x48,0x89,0xcf,0x8b,0x0e,0x3b,0x0f,
                           0x75,0x0a,0x48,0x83,0xc6,4,0x48,0x83,0xc7,4,0xf3,0xa6,
                           0x0f,(unsigned char)(k=="=="?0x94:0x95),0xc0,0x0f,0xb6,0xc0,0x5f,0x5e});
                }
                else if(k=="+")bytes({0x48,0x01,0xc8});
                else if(k=="-")bytes({0x48,0x29,0xc8});
                else if(k=="*")bytes({0x48,0x0f,0xaf,0xc1});
                else if(k=="/"||k=="%"){
                    bytes({0x48,0x85,0xc9,0x0f,0x84});ref("failure");
                    bytes({0x31,0xd2,0x48,0xf7,0xf1});if(k=="%")bytes({0x48,0x89,0xd0});
                }else{
                    static const map<string,unsigned char> cmp={{"==",0x94},{"!=",0x95},{"<",0x92},{"<=",0x96},{">",0x97},{">=",0x93}};
                    if(!cmp.count(k))full(f.body.at(op.pos));
                    bytes({0x48,0x39,0xc8,0x0f,cmp.at(k),0xc0,0x48,0x0f,0xb6,0xc0});
                }
                if(returns(i+1))finish();else bytes({0x50});
            }
        }
        label(loc(f.code.size()));
    }
    map<string,string> results;
    static uint32_t align(size_t n,uint32_t a){return uint32_t((n+a-1)&~size_t(a-1));}
    vector<unsigned char> image(const Program& p){
        if(!p.count("main"))throw runtime_error("Missing fn main()");
        for(auto& [n,f]:p)results[n]=f.result;
        call("fn:main");jump("success");runtime();
        for(auto& [n,f]:p)if(!f.test)emit(f);
        constexpr DWORD base=4096;
        DWORD imports=base+align(code.size(),4096);
        vector<unsigned char> idata(512);
        auto put=[&](size_t offset,const auto& v){memcpy(idata.data()+offset,&v,sizeof v);};
        IMAGE_IMPORT_DESCRIPTOR id{};
        id.OriginalFirstThunk=imports+48;id.FirstThunk=imports+88;id.Name=imports+128;
        put(0,id);memcpy(idata.data()+128,"KERNEL32.dll",13);
        size_t slot=0;
        for(string name:{"ExitProcess","GetStdHandle","WriteFile","ReadFile"}){
            size_t at=144+slot*32;
            U address=imports+at;
            put(48+slot*8,address);put(88+slot*8,address);
            memcpy(idata.data()+at+2,name.c_str(),name.size()+1);
            labels[name]=imports-base+88+slot*8;++slot;
        }
        for(auto& [at,name]:fixups){
            int32_t rel=int32_t(int64_t(labels.at(name))-int64_t(at+4));
            memcpy(code.data()+at,&rel,4);
        }
        // All code and imports are image-relative. An empty relocation block
        // permits the Windows loader to select an alternate image base.
        IMAGE_BASE_RELOCATION reloc{base,8};put(288,reloc);
        IMAGE_DOS_HEADER dos{};dos.e_magic=IMAGE_DOS_SIGNATURE;dos.e_lfanew=64;
        IMAGE_NT_HEADERS64 nt{};nt.Signature=IMAGE_NT_SIGNATURE;
        auto& h=nt.FileHeader;h.Machine=IMAGE_FILE_MACHINE_AMD64;h.NumberOfSections=2;
        h.SizeOfOptionalHeader=sizeof(IMAGE_OPTIONAL_HEADER64);
        h.Characteristics=IMAGE_FILE_EXECUTABLE_IMAGE|IMAGE_FILE_LARGE_ADDRESS_AWARE;
        auto& o=nt.OptionalHeader;o.Magic=IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        o.SizeOfCode=align(code.size(),512);o.SizeOfInitializedData=512;
        o.AddressOfEntryPoint=base;o.BaseOfCode=base;o.ImageBase=0x140000000ULL;
        o.SectionAlignment=4096;o.FileAlignment=512;o.MajorOperatingSystemVersion=6;
        o.MajorSubsystemVersion=6;o.SizeOfImage=imports+4096;o.SizeOfHeaders=512;
        o.Subsystem=IMAGE_SUBSYSTEM_WINDOWS_CUI;
        o.DllCharacteristics=IMAGE_DLLCHARACTERISTICS_NX_COMPAT|IMAGE_DLLCHARACTERISTICS_DYNAMIC_BASE;
        o.SizeOfStackReserve=1048576;o.SizeOfStackCommit=4096;o.SizeOfHeapReserve=1048576;o.SizeOfHeapCommit=4096;
        o.NumberOfRvaAndSizes=16;o.DataDirectory[1]={imports,40};o.DataDirectory[12]={imports+88,40};o.DataDirectory[5]={imports+288,8};
        IMAGE_SECTION_HEADER sections[2]{};
        auto& a=sections[0];memcpy(a.Name,".text",5);a.VirtualAddress=base;a.Misc.VirtualSize=DWORD(code.size());
        a.SizeOfRawData=o.SizeOfCode;a.PointerToRawData=512;a.Characteristics=IMAGE_SCN_CNT_CODE|IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE;
        auto& b=sections[1];memcpy(b.Name,".idata",6);b.VirtualAddress=imports;b.Misc.VirtualSize=512;
        b.SizeOfRawData=512;b.PointerToRawData=512+o.SizeOfCode;b.Characteristics=IMAGE_SCN_CNT_INITIALIZED_DATA|IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_WRITE;
        vector<unsigned char> out(512+o.SizeOfCode+512);
        memcpy(out.data(),&dos,sizeof dos);memcpy(out.data()+64,&nt,sizeof nt);
        memcpy(out.data()+64+sizeof nt,sections,sizeof sections);
        memcpy(out.data()+512,code.data(),code.size());memcpy(out.data()+b.PointerToRawData,idata.data(),512);
        return out;
    }
};
J direct(const Program& p,const fs::path& input){
    auto file=fs::absolute(input);
    auto dir=file.parent_path()/"build"/file.stem();
    auto path=dir/(file.stem().u8string()+".direct.exe");
    auto image=Win64{}.image(p);
    fs::create_directories(dir);
    ofstream output(path,ios::binary|ios::trunc);
    output.write((const char*)image.data(),image.size());output.close();
    if(!output)throw runtime_error("Cannot write "+path.u8string());
    return {{"ok",true},{"path",path.u8string()},{"bytes",image.size()},{"target","windows-x64"}};
}
}
