#ifndef WEATHER_HOTKEY_H
#define WEATHER_HOTKEY_H
/* Platform-independent parser and chord matching; shared by MW and Carbon. */
enum { HK_CTRL=1, HK_SHIFT=2, HK_ALT=4, HK_TEXT_CAP=64 };
typedef struct WeatherHotkey { int key, modifiers; char text[HK_TEXT_CAP]; } WeatherHotkey;
static char hk_upper(char c) { return c>='a'&&c<='z'?(char)(c-'a'+'A'):c; }
static int hk_equal(const char *a,const char *b) {
    while(*a&&*b&&hk_upper(*a)==hk_upper(*b)){++a;++b;}
    return *a==0&&*b==0;
}
static void hk_append(char *dest,const char *src) {
    while(*dest)++dest;
    while((*dest++=*src++)!=0){}
}
static int hk_key(const char *t) {
    int n=0,i=1;
    char c=hk_upper(t[0]);
    if(c&&t[1]==0&&((c>='A'&&c<='Z')||(c>='0'&&c<='9')))return c;
    if(c=='F'&&t[1]>='1'&&t[1]<='9'){
        while(t[i]>='0'&&t[i]<='9'&&i<=2){n=n*10+t[i]-'0';++i;}
        if(!t[i]&&n>=1&&n<=24)return 0x6f+n;
    }
    return 0;
}
static int hk_parse(const char *value,WeatherHotkey *out) {
    WeatherHotkey h={0,0,{0}};
    const char *p=value;
    char token[16],keyname[4]={0,0,0,0};
    int count=0;
    for(;;){
        int n=0,bit=0,k;
        while(*p==' '||*p=='\t')++p;
        while(*p&&*p!='+'&&*p!=' '&&*p!='\t'){
            if(n>=15)return 0;
            token[n++]=*p++;
        }
        if(!n||++count>4)return 0;
        token[n]=0;
        while(*p==' '||*p=='\t')++p;
        if(hk_equal(token,"Ctrl")||hk_equal(token,"Control"))bit=HK_CTRL;
        else if(hk_equal(token,"Shift"))bit=HK_SHIFT;
        else if(hk_equal(token,"Alt"))bit=HK_ALT;
        if(bit){if(h.modifiers&bit)return 0;h.modifiers|=bit;}
        else {k=hk_key(token);if(!k||h.key)return 0;h.key=k;}
        if(!*p)break;
        if(*p++!='+')return 0;
    }
    if(!h.key)return 0;
    if(h.modifiers&HK_CTRL)hk_append(h.text,"Ctrl + ");
    if(h.modifiers&HK_SHIFT)hk_append(h.text,"Shift + ");
    if(h.modifiers&HK_ALT)hk_append(h.text,"Alt + ");
    if(h.key>=0x70&&h.key<=0x87){
        int f=h.key-0x6f;keyname[0]='F';
        if(f>=10){keyname[1]=(char)('0'+f/10);keyname[2]=(char)('0'+f%10);}
        else keyname[1]=(char)('0'+f);
    }else keyname[0]=(char)h.key;
    hk_append(h.text,keyname);*out=h;return 1;
}
static void hk_load_value(const char *value,WeatherHotkey *out) {
    if(!hk_parse(value,out)) (void)hk_parse("Ctrl + F2",out);
}
/* Read the small [Hotkey] section from ANSI/UTF-8 (including BOM) or
   UTF-16 LE/BE files. Only ASCII keys and values are meaningful here. */
static int hk_space(char c){return c==' '||c=='\t';}
static char *hk_trim(char *s){
    char *end;
    while(hk_space(*s))++s;
    end=s;while(*end)++end;
    while(end>s&&hk_space(end[-1]))--end;
    *end=0;return s;
}
static int hk_ini_line(char *line,int *section,WeatherHotkey *out){
    char *s=hk_trim(line),*p,*v;
    if(!*s||*s==';'||*s=='#')return 0;
    for(p=s;*p&&*p!=';'&&*p!='#';++p){}
    *p=0;s=hk_trim(s);
    if(*s=='['){
        p=s+1;while(*p&&*p!=']')++p;
        if(*p!=']'){*section=0;return 0;}
        *p=0;*section=hk_equal(hk_trim(s+1),"Hotkey");return 0;
    }
    if(!*section)return 0;
    p=s;while(*p&&*p!='=')++p;
    if(!*p)return 0;
    *p=0;if(!hk_equal(hk_trim(s),"Combination"))return 0;
    v=hk_trim(p+1);
    p=v;while(*p)++p;
    if(p-v>=2&&v[0]=='"'&&p[-1]=='"'){p[-1]=0;++v;}
    return hk_parse(v,out)?1:-1;
}
static int hk_parse_ini(const unsigned char *bytes,unsigned size,WeatherHotkey *out){
    unsigned i=0,n=0,unit=1,c;
    int big=0,section=0,overflow=0,result=0;
    char line[256];
    if(size>=3&&bytes[0]==0xef&&bytes[1]==0xbb&&bytes[2]==0xbf)i=3;
    else if(size>=2&&bytes[0]==0xff&&bytes[1]==0xfe){i=2;unit=2;}
    else if(size>=2&&bytes[0]==0xfe&&bytes[1]==0xff){i=2;unit=2;big=1;}
    if((size-i)%unit)return -1;
    while(i<size){
        c=bytes[i];
        if(unit==2)c=big?(c<<8)|bytes[i+1]:c|((unsigned)bytes[i+1]<<8);
        i+=unit;
        if(c=='\r'||c=='\n'){
            if(!overflow){line[n]=0;result=hk_ini_line(line,&section,out);if(result)return result;}
            n=0;overflow=0;
        }else if(n<sizeof(line)-1){line[n++]=(char)(c>0&&c<128?c:'?');}
        else overflow=1;
    }
    if(!overflow){line[n]=0;return hk_ini_line(line,&section,out);}
    return 0;
}

/* Required modifiers must be held; extra modifiers do not block the shortcut. */
static int hk_edge(const WeatherHotkey *h,int primary_down,int mods,int focus,int *previous) {
    int chord=primary_down&&(mods&h->modifiers)==h->modifiers;
    int hit=chord&&!*previous&&focus;
    *previous=chord;return hit;
}
#endif
