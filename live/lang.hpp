#pragma once
// Included inside namespace live. The texts of the window in the language of the user.
// lang.py builds lang.inc from the files of the lang folder: the struct Texts with a member for every key,
// the names of the keys, and the built-in languages. The texts of a language stand in the order of the keys,
// each ends with a zero, and an empty one is taken from English.
#include "lang.inc"
static_assert(sizeof(Texts)==textCount*sizeof(const char*));
inline void fill(Texts& t,const char* p){
    auto slot=reinterpret_cast<const char**>(&t);
    for(int i=0;i<textCount;++i,p+=std::strlen(p)+1)if(*p)slot[i]=p;
}
inline Texts T=[]{Texts t{};fill(t,builtIn[0].text);return t;}();

// Languages from the folder `lang` beside the settings: a translator sees the work without a build.
struct Words{string code,text;};
inline std::vector<Words> added;
// A language file in the form of a built-in language. Unknown keys and lines that are not texts are left out.
inline string packed(const string& file){
    std::vector<string> texts(textCount);
    for(size_t at=file.starts_with("\xef\xbb\xbf")?3:0;at<file.size();){
        auto end=std::min(file.find('\n',at),file.size());
        string line=file.substr(at,end-at);at=end+1;
        auto cut=line.find('=');
        if(line.starts_with('#')||cut==string::npos)continue;
        auto trimmed=[](const string& s){
            auto a=s.find_first_not_of(" \t\r"),b=s.find_last_not_of(" \t\r");
            return a==string::npos?string():s.substr(a,b-a+1);
        };
        string key=trimmed(line.substr(0,cut)),text=trimmed(line.substr(cut+1));
        for(size_t n;(n=text.find("\\n"))!=string::npos;)text.replace(n,2,"\n");
        auto name=textNames;
        for(int i=0;i<textCount;++i,name+=std::strlen(name)+1)if(key==name)texts[i]=text;
    }
    string out;
    for(auto& text:texts)out.append(text.c_str(),std::strlen(text.c_str())+1);
    return out;
}
// A code of a language as it stands in the name of a file and in the settings: de, pt-BR.
inline bool tongueCode(const string& s){
    return s.size()>=2&&s.size()<=32&&s.front()!='-'&&s.back()!='-'&&
        std::all_of(s.begin(),s.end(),[](unsigned char c){return c=='-'||(c<128&&std::isalnum(c));});
}
inline const char* wordsOf(const string& code){
    for(auto& w:added)if(w.code==code)return w.text.data();
    for(auto& w:builtIn)if(code==w.code)return w.text;
    return nullptr;
}
inline std::vector<string> tongues(){
    std::vector<string> all;
    for(auto& w:builtIn)all.push_back(w.code);
    for(auto& w:added)if(std::find(all.begin(),all.end(),w.code)==all.end())all.push_back(w.code);
    return all;
}
// The name of a language in the language itself: the first text of its file.
inline string tongueName(const string& code){auto words=wordsOf(code);return words&&*words?words:code;}
// The languages of the system in the order of preference.
inline std::vector<string> systemTongues(){
    std::vector<string> out;
#ifdef _WIN32
    ULONG count=0,size=0;
    if(!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME,&count,nullptr,&size)||!size)return out;
    std::wstring all(size,0);
    if(!GetUserPreferredUILanguages(MUI_LANGUAGE_NAME,&count,all.data(),&size))return out;
    for(size_t at=0;at<all.size()&&all[at];){
        string tag;
        for(;at<all.size()&&all[at];++at)tag+=char(all[at]);
        out.push_back(std::move(tag));++at;
    }
#else
    @autoreleasepool{for(NSString* tag in NSLocale.preferredLanguages)out.push_back(tag.UTF8String);}
#endif
    return out;
}
// The languages the user would like, best first. The program takes them from the system, a test sets its own.
inline std::vector<string> preferred;
// The first of them that the program knows. For pt-PT it is pt, and without it any other pt.
inline string bestTongue(){
    auto known=tongues();
    auto same=[](const string& a,const string& b){
        return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](unsigned char x,unsigned char y){return std::tolower(x)==std::tolower(y);});
    };
    for(string tag:preferred)for(;;){
        for(auto& code:known)if(same(code,tag))return code;
        auto cut=tag.rfind('-');
        if(cut!=string::npos){tag.resize(cut);continue;}
        for(auto& code:known)if(same(code.substr(0,code.find('-')),tag))return code;
        break;
    }
    return "en";
}
// How numbers are written: the separators of thousands and of the fraction, and the units of size.
struct Digits{string group=",",point=".";std::vector<string> units,units1024;};
inline Digits digits;
// Speak the language with this code. Without a code, or when it is not known, the best of the wanted ones.
inline void speak(const string& code){
    auto words=code.empty()?nullptr:wordsOf(code);
    if(!words)words=wordsOf(bestTongue());
    Texts next{};fill(next,builtIn[0].text);fill(next,words);T=next;
    auto split=[](const char* units,const char* spare){
        std::vector<string> out;
        for(auto text:{units,spare}){
            out.clear();
            for(string rest=text;!rest.empty();){
                auto end=std::min(rest.find(' '),rest.size());
                if(end)out.push_back(rest.substr(0,end));
                rest.erase(0,end+1);
            }
            if(out.size()==6)break;
        }
        return out;
    };
    Texts english{};fill(english,builtIn[0].text);
    digits.units=split(T.units,english.units);digits.units1024=split(T.units_1024,english.units_1024);
    string sample=T.number;
    auto middle=sample.find("234");
    if(!sample.starts_with('1')||middle==string::npos||!sample.ends_with('5')||sample.size()<middle+5){sample=english.number;middle=sample.find("234");}
    digits.group=sample.substr(1,middle-1);digits.point=sample.substr(middle+3,sample.size()-middle-4);
}
// A text with the values in place of their names in braces.
inline string say(const char* text,std::initializer_list<std::pair<const char*,string>> values){
    string out;
    while(*text){
        if(auto end=*text=='{'?std::strchr(text,'}'):nullptr){
            string name(text+1,end);
            auto it=std::find_if(values.begin(),values.end(),[&](auto& v){return name==v.first;});
            if(it!=values.end()){out+=it->second;text=end+1;continue;}
        }
        out+=*text++;
    }
    return out;
}
// A name with its number, and two facts in one line.
inline string tag(const char* name,const string& value){return string(name)+"  "+value;}
inline string dot(const string& a,const string& b){return a+"   ·   "+b;}
