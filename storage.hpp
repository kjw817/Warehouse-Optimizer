#pragma once
#include "planner.hpp"
#include <filesystem>
#include <fstream>
#include <charconv>
namespace storage{
inline void write(std::ostream& o,const Warehouse& w){
    auto dims=[&](Dim d){for(int n:d)o<<' '<<n;};
    auto shelf=[&](Shelf s){dims(s.dim);o<<' '<<s.grams;};
    o<<(w.geometry==Warehouse::Geometry::Blocks?"WAREHOUSE_V4":"WAREHOUSE_V3")<<'\n'<<w.rows<<' '<<w.cols<<' '<<w.threshold<<' '<<w.color;shelf(w.standard);o<<'\n';
    o<<w.slots.size()<<'\n';
    for(const Slot& s:w.slots){o<<s.cell;shelf(s.shelf);o<<'\n';}
    o<<std::count(w.blocked.begin(),w.blocked.end(),1)<<'\n';
    for(int c=0;c<w.rows*w.cols;++c)if(w.blocked[c])o<<c<<'\n';
    o<<w.products.size()<<'\n';
    for(const Product* p:w.products.ordered()){
        o<<p->id<<' '<<std::quoted(p->name)<<' '<<std::quoted(p->category);dims(p->dim);
        o<<' '<<p->grams<<' '<<p->stack<<' '<<p->rotate<<' '<<p->qty<<' '<<p->frequency<<' '<<p->requests<<' '<<p->shipped<<' '<<(p->slot<0?-1:w.slots[p->slot].cell)<<'\n';
    }
    o<<w.log.size()<<'\n';w.log.each([&](int i,const string& s){o<<i<<' '<<std::quoted(s)<<'\n';});
    o<<"END\n";
}
inline void save(const Warehouse& w,const std::filesystem::path& file){
    // Reserve a directory exclusively to avoid following a stale temporary file.
    std::filesystem::path dir=file;dir+=".writing";
    const std::filesystem::path base=dir;
    unsigned suffix=0;
    while(!std::filesystem::create_directory(dir)){
        dir=base.string()+"."+std::to_string(++suffix);
    }
    std::filesystem::path temp=dir/"state";
    try{
        std::ofstream o(temp);o.exceptions(std::ios::badbit|std::ios::failbit);
        write(o,w);o.close();std::filesystem::rename(temp,file);
    }catch(...){std::error_code ec;std::filesystem::remove(temp,ec);std::filesystem::remove(dir,ec);throw;}
    std::error_code ec;std::filesystem::remove(dir,ec);
}
// Rows exist only while validating a V3 file. Every usable warehouse has block geometry.
inline Warehouse convertRows(const Warehouse& old){
    Warehouse result(old.rows,old.cols,old.standard);
    result.log=old.log;result.color=old.color;result.threshold=old.threshold;
    result.blocked=old.blocked;result.refresh();
    for(Slot& s:result.slots)s.shelf=old.slots[old.index[s.cell]].shelf;
    bool needsPlacement=false;
    for(const Product* p:old.products.ordered()){
        if(!p->qty){result.products.add(*p);continue;}
        int slot=result.index[old.slots[p->slot].cell];
        if(slot<0){needsPlacement=true;result.products.add(*p);}
        else result.place(*p,slot);
    }
    if(needsPlacement)applyPlan(result,layout(result));
    return result;
}
inline Warehouse read(std::istream& in,bool* converted=nullptr){
    string token;in>>token;require(token=="WAREHOUSE_V3"||token=="WAREHOUSE_V4","지원하지 않는 형식 또는 버전");
    Warehouse::Geometry shape=token=="WAREHOUSE_V4"?Warehouse::Geometry::Blocks:Warehouse::Geometry::LegacyRows;
    auto num=[&](I lo,I hi)->I{
        string t;require(bool(in>>t),"저장 파일 잘림");I n=0;
        auto end=t.data()+t.size();auto r=std::from_chars(t.data(),end,n);
        require(r.ec==std::errc{}&&r.ptr==end&&lo<=n&&n<=hi,"저장 숫자 형식/범위 오류");return n;
    };
    auto quoted=[&](size_t max){
        string s;in>>std::ws;require(in.peek()=='"'&&bool(in>>std::quoted(s)),"문자열 형식 오류");
        require(!s.empty()&&s.size()<=max,"문자열 길이 오류");
        for(unsigned char c:s)require(c>=32&&c!=127,"제어 문자 오류");
        return s;
    };
    auto dim=[&](){return Dim{int(num(1,10000)),int(num(1,10000)),int(num(1,10000))};};
    auto shelf=[&](){return Shelf{dim(),int(num(1,10000000))};};
    int rows=num(5,20),cols=num(5,20),threshold=num(0,1000000);bool color=num(0,1);
    Warehouse w(rows,cols,shelf(),shape);w.threshold=threshold;w.color=color;
    num(w.slots.size(),w.slots.size());
    for(Slot& s:w.slots){num(s.cell,s.cell);s.shelf=shelf();}
    int blocks=num(0,rows*cols);
    while(blocks--){int c=num(0,rows*cols-1);
        require(!w.blocked[c]&&w.index[c]<0&&c!=w.entrance(),"불법 장애물");w.blocked[c]=1;
    }
    w.refresh();int products=num(0,Products::limit);
    while(products--){
        Product p;p.id=num(1,999999);p.name=quoted(120);p.category=quoted(120);p.dim=dim();
        p.grams=num(1,10000000);p.stack=num(0,1);p.rotate=num(0,1);p.qty=num(0,1000000);
        p.frequency=num(0,1000000000);p.requests=num(0,1000000000);p.shipped=num(p.requests,p.requests*1000000);
        int cell=num(-1,rows*cols-1);
        require(!w.products.find(p.id),"중복 상품 ID");
        if(p.qty){
            require(cell>=0&&w.index[cell]>=0,"상품 좌표 오류");w.place(p,w.index[cell]);
        }else{require(cell==-1,"품절 위치 오류");w.products.add(p);}
    }
    int count=num(0,100000);for(int i=1;i<=count;++i){num(i,i);w.log.add(quoted(4096));}
    in>>token;require(token=="END","종료 표식 오류");in>>std::ws;require(in.eof(),"불필요한 저장 데이터");
    bool legacy=shape==Warehouse::Geometry::LegacyRows;
    if(legacy)w=convertRows(w);
    if(converted)*converted=legacy;
    return w;
}
inline Warehouse load(const std::filesystem::path& file,bool* converted=nullptr){
    require(std::filesystem::file_size(file)<=512ULL*1024*1024,"저장 파일 크기 초과");
    std::ifstream in(file);require(bool(in),"저장 파일 열기 실패");return read(in,converted);
}
}
