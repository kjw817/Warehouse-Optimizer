#pragma once
#include "planner.hpp"
#include <iostream>
#include <chrono>
using std::cout;
struct Cancel{};
struct Back{};
struct End{};
inline string activeHelp;
inline void section(const string& title){cout<<"\n========== "<<title<<" ==========\n";}
inline string line(const string& prompt){
    for(;;){
        cout<<prompt<<(activeHelp.empty()?" (/ 취소)":" (? 도움말 / 취소)")<<" > "<<std::flush;
        string s;if(!std::getline(std::cin,s))throw End{};
        size_t a=s.find_first_not_of(" \t\r"),b=s.find_last_not_of(" \t\r");
        s=a==string::npos?"":s.substr(a,b-a+1);
        if(s=="/")throw Back{};
        if(s=="?"&&!activeHelp.empty()){section("도움말");cout<<activeHelp<<'\n';continue;}
        return s;
    }
}
inline string boundText(int value,int scale){
    string digits=std::to_string(value);
    if(scale==0)return digits;
    if(int(digits.size())<=scale)digits.insert(0,scale+1-digits.size(),'0');
    digits.insert(digits.size()-scale,".");
    return digits;
}
inline int decimal(string s,int scale,int lo,int hi){
    size_t dot=s.find('.');string whole=s.substr(0,dot),frac=dot==string::npos?"":s.substr(dot+1);
    require(!whole.empty()&&(dot==string::npos||(!frac.empty()&&scale>0))&&int(frac.size())<=scale,"입력 정밀도: "+(scale?"소수 "+std::to_string(scale)+"자리까지":"정수만 허용"));
    frac.append(scale-frac.size(),'0');I n=0;
    for(char c:whole+frac){require(c>='0'&&c<='9',"양의 십진수 또는 0을 입력하세요");n=n*10+c-'0';if(n>hi)throw std::runtime_error("최댓값은 "+boundText(hi,scale)+"입니다.");}
    if(n<lo)throw std::runtime_error("최솟값은 "+boundText(lo,scale)+"입니다.");
    return n;
}
inline int number(const string& prompt,int lo,int hi,int scale=0,int fallback=-1,bool zeroBack=false){
    string hint=prompt+" ["+boundText(lo,scale)+"~"+boundText(hi,scale)+"]"+(zeroBack?" (0 뒤로)":"");
    for(;;){string s=line(hint);if(zeroBack&&s=="0")throw Back{};if(s.empty()&&fallback>=lo&&fallback<=hi)return fallback;
        try{return decimal(s,scale,lo,hi);}catch(const std::runtime_error& e){cout<<e.what()<<'\n';}
    }
}
inline int positiveOrBack(const string& prompt,int lo,int hi){return number(prompt,lo,hi,0,-1,true);}
inline bool yes(const string& msg){
    for(;;){string s=line(msg+" [Y/N]");if(s=="Y"||s=="y")return true;if(s=="N"||s=="n")return false;cout<<"Y 또는 N을 입력하세요.\n";}
}
inline string nameInput(const string& msg){
    for(;;){string s=line(msg);if(!s.empty()&&s.size()<=120&&std::none_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;}))return s;
        cout<<"1~120바이트의 일반 문자를 입력하세요.\n";}
}
inline Dim dimensions(){return {number("가로(cm)",1,10000,1),number("깊이(cm)",1,10000,1),number("높이(cm)",1,10000,1)};}
inline Shelf shelfInput(bool defaults){
    if(defaults&&yes("기본 선반 100×60×50 cm, 100 kg 사용"))return {};
    return {dimensions(),number("최대 하중(kg)",1,10000000,3)};
}
inline string dims(Dim d){std::ostringstream s;s<<d[0]/10.0<<"×"<<d[1]/10.0<<"×"<<d[2]/10.0<<" cm";return s.str();}
inline void fitInfo(const Product& p,const Shelf& s){
    Fit f=capacity(p,s);
    cout<<"  선반 "<<dims(s.dim)<<" / "<<s.grams/1000.0<<" kg, 적재 방향 "<<dims(f.orientation)
        <<" | 공간 "<<f.space<<" 하중 "<<f.load<<" K="<<f.k<<" 추가 "<<f.k-p.qty
        <<" | 잔여 "<<(volume(s.dim)-p.qty*volume(p.dim))/1e6<<" L, "<<(s.grams-I(p.qty)*p.grams)/1000.0<<" kg\n";
}
inline void detail(const Warehouse& w,const Product& p){
    cout<<p.id<<' '<<p.name<<" ["<<p.category<<"] "<<p.qty<<"개 "<<w.location(p.slot)<<" | "<<dims(p.dim)<<" "<<p.grams/1000.0<<" kg"
        <<" 적층 "<<(p.stack?"Y":"N")<<" 회전 "<<(p.rotate?"Y":"N")<<" | 총 "<<p.qty*volume(p.dim)/1e6<<" L "<<I(p.qty)*p.grams/1000.0
        <<" kg | 예상 "<<p.frequency<<" 성공 요청 "<<p.requests<<" 출고량 "<<p.shipped<<" 점수 "<<p.score()<<'\n';
    if(p.slot>=0)fitInfo(p,w.slots[p.slot].shelf);
}
inline void mapView(const Warehouse& w,const vector<int>& path={},const vector<int>& targets={},const vector<int>& pickups={},const char* stopLabel="수집 위치"){
    vector<char> trail(w.index.size()),goal(w.index.size()),pickup(w.index.size());
    vector<string> exits(w.index.size());
    for(size_t i=1;i<path.size();++i){
        int step=path[i]-path[i-1];
        char arrow=step==1?'>':step==-1?'<':step==w.cols?'v':'^';
        string& arrows=exits[path[i-1]];
        if(arrows.find(arrow)==string::npos)arrows+=arrow;
    }
    for(int c:path)trail[c]=1;
    for(int c:targets)goal[c]=1;
    for(int c:pickups)pickup[c]=1;
    cout<<"E 입구  . 통로  # 장애물  [] 빈 선반  [ID] 상품\n";
    int width=4;
    if(!path.empty()){
        bool roundTrip=path.back()==w.entrance();
        cout<<"S 출발 직후  F "<<(roundTrip?"복귀 직전":"도착")<<"  S/F 두 지점이 겹침  @ "<<stopLabel<<"  ! 목표 선반  ^ 위  v 아래  < 왼쪽  > 오른쪽\n";
        cout<<"출발 "<<w.label(path.front());
        if(path.size()>1)cout<<" → "<<w.label(path[1]);
        cout<<"  |  도착 ";
        if(path.size()>1)cout<<w.label(path[path.size()-2])<<" → ";
        cout<<w.label(path.back())<<'\n';
        int start=path.size()>1?path[1]:-1;
        int finish=roundTrip&&path.size()>1?path[path.size()-2]:path.back();
        for(int c=0;c<int(trail.size());++c)if(trail[c]){
            string marker;
            if(c==w.entrance())exits[c]=pickup[c]?"E@":"E";
            else{
                if(c==start)marker=c==finish?"S/F":"S";
                else if(c==finish)marker="F";
                exits[c]=(pickup[c]?"@":"")+(marker.empty()?exits[c]:marker);
            }
            width=std::max(width,1+int(exits[c].size()));
        }
    }
    for(const Slot& s:w.slots)if(s.id){
        int length=std::to_string(s.id).size()+2+goal[s.cell];
        width=std::max(width,length+1);
    }
    cout<<"   ";
    for(int col=0;col<w.cols;++col)cout<<std::setw(width)<<w.label(col).substr(3);
    cout<<'\n';
    for(int r=0;r<w.rows;++r){
        cout<<w.label(r*w.cols).substr(0,3);
        for(int x=0;x<w.cols;++x){int c=r*w.cols+x,j=w.index[c];string v;
            if(j>=0)v=(goal[c]?"![":"[")+(w.slots[j].id?std::to_string(w.slots[j].id):"")+"]";
            else if(trail[c])v=exits[c];
            else v=c==w.entrance()?"E":w.blocked[c]?"#":".";
            if(w.color&&(goal[c]||trail[c]))cout<<"\033[36m";
            cout<<std::setw(width)<<v;
            if(w.color&&(goal[c]||trail[c]))cout<<"\033[0m";
        }cout<<'\n';
    }
}
inline void low(const Warehouse& w){
    int count=0;for(const Product* p:w.products.sorted())if(p->qty<=w.threshold){
        cout<<(p->qty?"부족 ":"품절 ")<<p->id<<' '<<p->name<<" "<<p->qty<<"개\n";++count;}
    cout<<"기준 "<<w.threshold<<"개 이하 "<<count<<"종\n";
}
inline void statusSummary(const Warehouse& w){
    I vol=0,weight=0,used=0,load=0,units=0;int active=0,shortages=0;
    for(const Slot& s:w.slots){vol+=volume(s.shelf.dim);weight+=s.shelf.grams;}
    for(const Product* p:w.products.ordered()){
        if(p->qty<=w.threshold)++shortages;
        if(p->qty){++active;units+=p->qty;used+=p->qty*volume(p->dim);load+=I(p->qty)*p->grams;}
    }
    cout<<"등록 "<<w.products.size()<<" 활성 "<<active<<" 총 재고 "<<units<<"개\n전체/사용/빈 슬롯 "<<w.slots.size()<<'/'<<active<<'/'<<w.slots.size()-active<<" 점유율 "<<100.0*active/w.slots.size()<<"%\n"
        <<"전체/사용/잔여 부피(L) "<<vol/1e6<<'/'<<used/1e6<<'/'<<(vol-used)/1e6<<" 사용률 "<<100.0*used/vol<<"%\n"
        <<"전체/사용/잔여 하중(kg) "<<weight/1000.0<<'/'<<load/1000.0<<'/'<<(weight-load)/1000.0<<" 사용률 "<<100.0*load/weight<<"%\n"
        <<"부족·품절 "<<shortages<<"종 ("<<w.threshold<<"개 이하, 상품 메뉴의 재고 부족에서 조회)\n";
}
inline void status(const Warehouse& w){
    section("창고 현황");
    mapView(w);
    statusSummary(w);
    if(!w.products.size()){cout<<"등록된 상품이 없습니다.\n";return;}
    cout<<"\nID  상품명  수량  위치\n";
    for(const Product* p:w.products.sorted())
        cout<<p->id<<"  "<<p->name<<"  "<<p->qty<<"개  "<<(p->qty?w.location(p->slot):"품절")<<'\n';
    for(;;){
        int id=positiveOrBack("상세 조회할 상품 ID",1,999999);
        const Product* p=w.products.find(id);
        if(p){section("상품 상세");detail(w,*p);}
        else cout<<"등록되지 않은 ID입니다.\n";
    }
}
inline double percent(I before,I after){return before?100.0*(before-after)/before:0;}
inline void costs(I before,I after){cout<<"비용 "<<before<<" → "<<after<<" 절감 "<<before-after<<" ("<<percent(before,after)<<"%)\n";}
inline void movement(const Warehouse& old,const Warehouse& dest,const Plan& a,bool onlyChanges=false){
    I qty=0,vol=0,mass=0;int moved=0;
    for(size_t j=0;j<a.size();++j)if(a[j]){
        const Product& p=*old.products.find(a[j]);const Slot& s=dest.slots[j];
        if(onlyChanges&&p.slot==int(j))continue;
        cout<<p.id<<' '<<p.name<<" 점수 "<<p.score()<<" "<<old.location(p.slot)<<"(거리 "<<old.slots[p.slot].dist<<") → "<<dest.location(j)<<"(거리 "<<s.dist<<") "<<p.qty<<"개 "<<p.qty*volume(p.dim)/1e6<<" L "<<I(p.qty)*p.grams/1000.0<<" kg\n";fitInfo(p,s.shelf);
        if(old.location(p.slot)!=dest.location(j)){++moved;qty+=p.qty;vol+=p.qty*volume(p.dim);mass+=I(p.qty)*p.grams;}
    }
    cout<<"위치 변경 "<<moved<<"종 "<<qty<<"개 "<<vol/1e6<<" L "<<mass/1000.0<<" kg\n";costs(old.cost(),planCost(dest,a));
}
inline void comparison(const Warehouse& w){
    cout<<"독립 편도 배치 비용: 현재 "<<w.cost()<<'\n';
    for(Policy p:{Policy::Arrival,Policy::Random,Policy::Frequency}){
        cout<<(p==Policy::Arrival?"입고순":p==Policy::Random?"무작위 배치 번호 42":"빈도순")<<' ';costs(w.cost(),planCost(w,layout(w,p)));
    }
    vector<const Product*> items=w.products.ordered();vector<int> queries;
    for(const Product* p:items)queries.push_back(p->id);
    queries.push_back(0);
    for(bool tree:{false,true}){
        I comparisons=0,hits=0;
        auto start=std::chrono::steady_clock::now();
        for(int k=0;k<100;++k)for(int id:queries){
            if(tree){if(w.products.find(id,&comparisons))++hits;}
            else for(const Product* p:items){++comparisons;if(p->id==id){++hits;break;}}
        }
        auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
        cout<<(tree?"BST":"순차")<<" 100회 반복, 적중 "<<hits<<" 비교 "<<comparisons<<" 시간 "<<ns<<" ns\n";
    }
}
