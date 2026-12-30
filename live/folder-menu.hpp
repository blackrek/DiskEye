#pragma once
#include "reader.hpp"
#include <shlobj.h>
#pragma comment(lib,"advapi32")
#pragma comment(lib,"shell32")

// "Open in DiskEye" in the menu of a folder and of a disk in File Explorer. The commands are in the registry
// of the current user, so no administrator rights are needed. Without the switch in the settings nothing is written.
namespace folder_menu {
using reader::Path;
constexpr const wchar_t* places[]={L"Directory\\shell\\DiskEye",L"Directory\\Background\\shell\\DiskEye",L"Drive\\shell\\DiskEye"};
// Where the classes of the user are. The tests use a key of their own.
inline Path classes=L"Software\\Classes\\";

inline Path program(){
    Path p(32768,0);p.resize(GetModuleFileNameW(nullptr,p.data(),DWORD(p.size())));return p;
}
// %V is the path of the folder. For a disk it ends with a backslash, see `argument`.
inline Path command(const Path& exe){return L"\""+exe+L"\" \"%V\"";}
inline Path value(const Path& key,const wchar_t* name=nullptr){
    wchar_t text[33000];DWORD size=sizeof(text);
    if(RegGetValueW(HKEY_CURRENT_USER,(classes+key).c_str(),name,RRF_RT_REG_SZ,nullptr,text,&size))return {};
    return text;
}
inline bool on(){return !value(Path(places[0])+L"\\command").empty();}
inline bool put(const Path& key,const wchar_t* name,const Path& text){
    return !RegSetKeyValueW(HKEY_CURRENT_USER,(classes+key).c_str(),name,REG_SZ,text.c_str(),DWORD((text.size()+1)*sizeof(wchar_t)));
}
inline void told(){SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);}
inline void off(){
    for(auto place:places)RegDeleteTreeW(HKEY_CURRENT_USER,(classes+place).c_str());
    told();
}
// Adds the command to all the places or, when one of them cannot be written, to none.
inline bool add(const Path& label){
    auto exe=program();bool good=true;
    for(auto place:places)
        good=good&&put(place,nullptr,label)&&put(place,L"Icon",L"\""+exe+L"\"")
            &&put(place,L"MultiSelectModel",L"Single")&&put(Path(place)+L"\\command",nullptr,command(exe));
    if(good)told();else off();
    return good;
}
// Keeps the command working after the program was moved and in the language of the window.
// The command of another copy of the program stays while that copy exists.
inline void refresh(const Path& label){
    auto now=value(Path(places[0])+L"\\command");
    if(now.empty())return;
    auto end=now.find(L'"',1);
    Path exe=now[0]==L'"'&&end!=Path::npos?now.substr(1,end-1):Path();
    bool own=now==command(program());
    if(own?value(places[0])!=label:GetFileAttributesW(exe.c_str())==INVALID_FILE_ATTRIBUTES)add(label);
}
// The path in the command line. File Explorer passes the root of a disk as "C:\", and the closing quote after
// a backslash becomes a part of the path.
inline Path argument(Path text){
    if(!text.empty()&&text.back()==L'"')text.back()=L'\\';
    return text;
}
}
