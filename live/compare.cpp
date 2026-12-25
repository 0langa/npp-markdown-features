// Prints hashes of everything the core produces, to compare x86 with x64.
#include "core/DocumentStats.h"
#include "core/HtmlExport.h"
#include "core/InlineFormatting.h"
#include "core/LineDiff.h"
#include "core/LinkTools.h"
#include "core/ListEditing.h"
#include "core/MarkdownDocument.h"
#include "core/MarkdownOutline.h"
#include "core/PreviewUrl.h"
#include "core/Slug.h"
#include "core/Strings.h"
#include "core/TableEditing.h"
#include "core/TocGenerator.h"
#include "rendering/MarkdownRenderer.h"
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
using namespace nmf; using L=std::vector<std::string>;
static std::map<std::string,unsigned long long> H;
static void add(const char* k,const std::string& s){ auto& h=H.emplace(k,1469598103934665603ull).first->second; for(unsigned char c:s){ h^=c; h*=1099511628211ull; } h^=s.size(); h*=1099511628211ull; }
static std::string J(const L& l){ std::string s; for(auto&x:l){s+=x;s+='\n';} return s; }
static unsigned long long state=88172645463325252ull; static unsigned rnd(unsigned n){ state^=state<<13; state^=state>>7; state^=state<<17; return n?(unsigned)((state>>11)%n):0; }
int main(int argc,char**argv){
  std::vector<L> ex; std::string all;
  for(int f=2;f<argc;++f){ std::ifstream in(argv[f],std::ios::binary); std::stringstream b; b<<in.rdbuf(); all+=b.str(); auto lines=SplitLines(b.str());
    for(size_t i=0;i<lines.size();++i){ if(lines[i].rfind("```````````````````````````````` example",0)!=0) continue; L md; for(++i;i<lines.size()&&lines[i]!=".";++i){ std::string s; for(size_t k=0;k<lines[i].size();){ if(lines[i].compare(k,3,"\xE2\x86\x92")==0){ s+='\t'; k+=3; } else s+=lines[i][k++]; } md.push_back(s); } ex.push_back(md); } }
  const int count=atoi(argv[1]); MarkdownRenderer renderer; const std::wstring doc=L"C:\\some folder\\sub\\a.md";
  const char* bits[]={"|","`","```\n","\n","\r\n","\t","[","]","(",")","<",">","![","](","\\","*","- ","1. ","99. ","---\n","#","&amp;","%C3","\xFF","\xF0\x9F\x9A\x80","\xC3\xBC"};
  for(int it=0;it<count+(int)ex.size();++it){
    L d; if(it<(int)ex.size()) d=ex[it]; else if(rnd(2)){ for(unsigned p=0,m=1+rnd(4);p<m;++p){ const auto& e=ex[rnd((unsigned)ex.size())]; d.insert(d.end(),e.begin(),e.end()); if(rnd(2)) d.push_back(""); } } else { const unsigned from=rnd((unsigned)all.size()),size=rnd(900); std::string t=all.substr(from,size); for(unsigned i=rnd(12);i>0;--i){ const unsigned at=rnd((unsigned)t.size()+1),bit=rnd(sizeof(bits)/sizeof(*bits)); t.insert(at,bits[bit]); } d=SplitLines(t); }
    if(d.empty()) d.push_back(""); const MarkdownDocument m(d); add("html",m.RenderHtml()); add("page",renderer.Render(J(d)).documentHtml);
    const auto c=CleanupDocumentLines(d,CleanupOptions{}); add("format",J(c)); for(const auto& e:DiffLines(d,c)) add("diff",std::to_string((int)e.kind)+":"+std::to_string(e.line)+":"+e.text);
    const int line=(int)rnd((unsigned)d.size()); add("renumber",J(RenumberListAt(d,line,RepeatedNumbers::Count))); bool ch=false; add("toc",J(UpdateToc(d,line,ch))+(ch?"1":"0"));
    const auto s=ComputeStats(m); add("stats",std::to_string(s.words)+","+std::to_string(s.characters)); const auto r=CheckDocumentLinks(m,doc); add("links",std::to_string(r.links)+","+std::to_string(r.issues.size())); for(const auto& i:r.issues) add("issues",std::to_string(i.line)+i.target);
    for(const auto& l:d){ add("slug",GithubSlug(l)); add("task",ToggleTaskCheckbox(l)); if(auto n=ContinuationForLine(l)) add("continue","y"); add("cells",J(SplitTableRow(l))+std::to_string(CellIndexForColumn(l,rnd((unsigned)l.size()+3)))); if(auto k=LinkAtPosition(l,rnd((unsigned)l.size()+2))) add("linkat",k->target); add("wide",WideToUtf8(Utf8ToWideLossy(l))); }
    for(size_t i=0;i+1<d.size();++i) if(auto t=ParseTable(L(d.begin()+i,d.begin()+std::min(d.size(),i+4)))){ InsertTableColumn(*t,rnd(5)); add("table",J(FormatTable(*t))); CycleTableColumnAlignment(*t,rnd(5)); DeleteTableColumn(*t,rnd(5)); add("table",J(FormatTable(*t))); }
    add("quote",J(ToggleBlockquoteLines(d)));
  }
  std::printf("documents %d\n",count+(int)ex.size()); for(const auto& h:H) std::printf("%-9s %016llx\n",h.first.c_str(),h.second); std::fprintf(stderr,"pointer size %d\n",(int)sizeof(void*)); return 0; }
