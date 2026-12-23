#pragma once
#include "structures.hpp"
#include <sstream>
#include <iomanip>
#include <numeric>
#include <random>
using std::vector;
using std::string;
inline void require(bool ok,const string& message){if(!ok)throw std::runtime_error(message);}
struct Shelf{Dim dim{1000,600,500};int grams=100000;};
struct Fit{Dim orientation;I space=0,load=0,k=0;};
inline I volume(Dim d){return I(d[0])*d[1]*d[2];}
inline Fit capacity(const Product& p,const Shelf& s){
    Dim perm{0,1,2};
    Fit best{p.dim,0,s.grams/p.grams,0};
    do{
        Dim d{p.dim[perm[0]],p.dim[perm[1]],p.dim[perm[2]]};
        I space=I(s.dim[0]/d[0])*(s.dim[1]/d[1])*(d[2]>s.dim[2]?0:p.stack?s.dim[2]/d[2]:1);
        I k=std::min(space,best.load);
        if(perm==Dim{0,1,2} || k>best.k)best={d,space,best.load,k};
    }while(p.rotate && std::next_permutation(perm.begin(),perm.end()));
    return best;
}
struct Slot{int cell,access;Shelf shelf;int id=0,dist=-1;};
struct Paths{
    vector<int> dist,parent;
    vector<int> path(int goal) const{
        require(dist.at(goal)>=0,"접근 불가");
        Stack<int> reverse(dist[goal]+1);
        for(int c=goal;c!=-1;c=parent[c])reverse.push(c);
        vector<int> result;while(!reverse.empty())result.push_back(reverse.pop());
        return result;
    }
};
struct Warehouse{
    int rows,cols,threshold=5;
    bool color=true;
    enum class Geometry { Blocks, LegacyRows };
    Geometry geometry;
    Shelf standard;
    vector<Slot> slots;
    vector<int> index;
    vector<char> blocked;
    Paths entry;
    Products products;
    Log log;
    explicit Warehouse(int r=10,int c=10,Shelf shelf={},Geometry shape=Geometry::Blocks):rows(r),cols(c),geometry(shape),standard(shelf){
        require(r>=5&&r<=20&&c>=5&&c<=20,"격자 범위 5~20");
        index.assign(r*c,-1);blocked.resize(r*c);
        auto blockAxis=[](int pos,int length){return pos%3!=0 && pos<=3*((length-1)/3);};
        for(int y=1;y<r-1;++y)if(y%3)for(int x=1;x<c-1;++x){
            if(shape==Geometry::Blocks&&(!blockAxis(y,r)||!blockAxis(x,c)))continue;
            int cell=y*c+x;
            index[cell]=static_cast<int>(slots.size());
            slots.push_back({cell,cell+(y%3==1?-c:c),shelf});
        }
        refresh();
    }
    int entrance() const{return rows/2*cols;}
    string label(int c) const{
        std::ostringstream s;s<<'R'<<std::setw(2)<<std::setfill('0')<<c/cols+1<<'C'<<std::setw(2)<<c%cols+1;return s.str();
    }
    string location(int slot) const{return slot<0?"위치 없음":label(slots.at(slot).cell);}
    Paths bfs(int from) const{
        Paths p{vector<int>(rows*cols,-1),vector<int>(rows*cols,-1)};
        Queue<int> q(rows*cols);q.push(from);p.dist[from]=0;
        while(!q.empty()){
            int c=q.pop();
            for(int n:{c-cols,c+cols,c%cols?c-1:-1,c%cols+1<cols?c+1:-1}){
                if(n<0||n>=rows*cols||index[n]>=0||blocked[n]||p.dist[n]>=0)continue;
                p.dist[n]=p.dist[c]+1;p.parent[n]=c;q.push(n);
            }
        }
        return p;
    }
    void refresh(){
        Paths p=bfs(entrance());
        vector<int> access;
        for(const Slot& s:slots){
            int best=s.access;
            if(geometry==Geometry::Blocks){
                best=-1;
                for(int n:{s.cell-cols,s.cell+cols,s.cell-1,s.cell+1})
                    if(p.dist[n]>=0&&(best<0||p.dist[n]<p.dist[best]))best=n;
            }
            require(best>=0&&p.dist[best]>=0,"빈 선반 포함 접근 통로 차단: "+label(s.cell));
            access.push_back(best);
        }
        entry=std::move(p);
        for(size_t i=0;i<slots.size();++i){slots[i].access=access[i];slots[i].dist=entry.dist[access[i]];}
    }
    void addDefaultObstacles(){
        // Pick two separated aisle cells. Small grids can use the outer aisle.
        int count=std::count(blocked.begin(),blocked.end(),1);
        for(int start:{2*cols+3,(rows-4)*cols+cols-3}){
            if(count>=2)break;
            for(int step=0;step<rows*cols;++step){
                int c=(start+step)%(rows*cols);
                if(c==entrance()||index[c]>=0||blocked[c])continue;
                blocked[c]=1;
                try{refresh();}catch(const std::runtime_error&){blocked[c]=0;continue;}
                ++count;break;
            }
        }
        require(count>=2,"기본 장애물 배치 실패");
    }
    I cost() const{
        I sum=0;for(const Product* p:products.ordered())if(p->qty)sum+=p->score()*slots[p->slot].dist;
        return sum;
    }
    vector<int> byDistance() const{
        vector<int> order(slots.size());std::iota(order.begin(),order.end(),0);
        std::stable_sort(order.begin(),order.end(),[&](int a,int b){return slots[a].dist<slots[b].dist;});return order;
    }
    vector<int> receiptCandidates(const Product& p,int qty) const{
        vector<int> candidates;
        if(p.slot>=0&&qty<=capacity(p,slots[p.slot].shelf).k)candidates.push_back(p.slot);
        vector<int> order=byDistance();
        Dim preference=p.score()>=15?Dim{0,1,2}:p.score()>=5?Dim{1,0,2}:Dim{2,1,0};
        for(int zone:preference){
            vector<int> group;
            for(size_t i=0;i<order.size();++i){
                int j=order[i];const Slot& s=slots[j];
                if(int(i*3/order.size())!=zone||j==p.slot||s.id||capacity(p,s.shelf).k<qty)continue;
                group.push_back(j);
            }
            if(p.score()<5)std::stable_sort(group.begin(),group.end(),[&](int a,int b){return slots[a].dist>slots[b].dist;});
            candidates.insert(candidates.end(),group.begin(),group.end());
        }
        return candidates;
    }
    int recommend(const Product& p,int qty) const{
        vector<int> candidates=receiptCandidates(p,qty);
        return candidates.empty()?-1:candidates.front();
    }
    void place(Product p,int j){
        require(j>=0&&j<int(slots.size())&&(!slots[j].id||slots[j].id==p.id)&&p.qty>0&&p.qty<=1000000&&p.qty<=capacity(p,slots[j].shelf).k,"선반 수용량 또는 점유 오류");
        Product* old=products.find(p.id);
        if(old&&old->slot>=0)slots[old->slot].id=0;
        p.slot=j;
        if(old)*old=p;else products.add(p);
        slots[j].id=p.id;
    }
    bool ship(int id,int qty){
        Product* p=products.find(id);
        if(!p||qty<=0||p->qty<qty)return false;
        require(p->requests<1000000000LL&&p->shipped<=1000000000000000LL-qty,"출고 이력 상한");
        p->qty-=qty;++p->requests;p->shipped+=qty;
        if(!p->qty){slots[p->slot].id=0;p->slot=-1;}
        return true;
    }
};
inline vector<Product> catalog(){
    const char* names[]={"충전기","USB 케이블","마우스","키보드","이어폰","건전지","노트북","모니터","책","노트","볼펜","텀블러","우산","물티슈","세제","휴지"};
    const int data[][7]={
        {10,10,5,200,50,20,0},{10,8,3,100,80,18,0},{15,10,6,200,30,25,0},{45,15,5,800,20,10,0},
        {10,10,4,100,25,8,0},{8,5,3,100,40,16,1},{40,30,8,2500,5,3,0},{60,20,40,5000,2,4,0},
        {25,18,3,600,20,6,2},{30,21,2,300,30,12,2},{15,2,2,20,80,22,2},{10,10,25,400,4,2,1},
        {80,8,8,500,8,7,1},{20,12,6,500,25,15,1},{15,10,28,2000,10,9,1},{20,20,15,300,12,11,1}};
    vector<Product> items;
    for(int i=0;i<16;++i){
        const int* d=data[i];
        bool stack=i!=7&&i!=11&&i!=14;
        items.push_back({101+i,names[i],std::array<string,3>{"전자기기","생활용품","문구"}[d[6]],{10*d[0],10*d[1],10*d[2]},d[3],stack,stack&&i!=6,d[4],d[5]});
    }
    return items;
}
inline Warehouse sample(){
    Warehouse w;w.addDefaultObstacles();w.slots[0].shelf.dim[0]=450;w.slots[1].shelf.dim[2]=180;w.slots[2].shelf.grams=10000;
    vector<int> slots=w.byDistance();
    vector<Product> items=catalog();
    for(int i:{6,3,9,1,5,8,11,0,2,4,7,10}){
        vector<int> order=slots;
        if(items[i].frequency>=15)std::reverse(order.begin(),order.end());
        for(int j:order)if(!w.slots[j].id&&capacity(items[i],w.slots[j].shelf).k>=items[i].qty){
            w.place(items[i],j);break;
        }
    }
    return w;
}
