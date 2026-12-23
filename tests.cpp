#include "actions.hpp"
#include "storage.hpp"
#include <cassert>
#include <functional>
#include <limits>

static string snapshot(const Warehouse& w){std::ostringstream s;storage::write(s,w);return s.str();}
template<class F> static void rejected(F f){bool failed=false;try{f();}catch(const std::exception&){failed=true;}assert(failed);}
static Product box(int id,Dim d={300,200,100}){
    Product p{id,"상자 "+std::to_string(id),"테스트 분류",d,2000,true,false,1,20};return p;
}
static void capacities(){
    Shelf s;Product p=box(1);
    assert(capacity(p,s).k==45);p.stack=false;assert(capacity(p,s).k==9);
    p.dim={1500,100,100};p.rotate=true;assert(!capacity(p,s).k);
    p.dim={100,100,501};p.rotate=false;assert(!capacity(p,s).k);
    p.dim={400,700,300};Shelf rotated{{700,400,300},100000};
    assert(!capacity(p,rotated).k);p.rotate=true;assert(capacity(p,rotated).k==1);
    p=box(1,{200,200,100});p.grams=25000;assert(capacity(p,s).k==4);
    p.rotate=true;p.dim={100,100,100};assert(capacity(p,s).orientation==p.dim);
    p=box(1,{1,1,1});p.grams=1;Fit max=capacity(p,{{10000,10000,10000},10000000});
    assert(max.space==1000000000000LL&&max.k==10000000);
    for(string t:{"nan","inf","-1","1e9","1.00","9999999999999999999","0","1."})
        rejected([&]{decimal(t,1,1,10000);});
    assert(decimal("0.1",1,1,10000)==1&&decimal("0.001",3,1,10000000)==1);
}
static void structures(){
    Queue<int> q(2);q.push(1);q.push(2);rejected([&]{q.push(3);});assert(q.pop()==1);q.push(3);assert(q.pop()==2&&q.pop()==3);rejected([&]{q.pop();});
    Stack<int> s(2);s.push(1);s.push(2);rejected([&]{s.push(3);});s.push(3,true);assert(s.pop()==3&&s.pop()==2);rejected([&]{s.pop();});
    Products tree;for(int id:{4,2,6,1,3})tree.add(box(id));Products copy=tree;
    copy.find(4)->qty=3;assert(tree.find(4)->qty==1&&!tree.find(5));auto sorted=tree.sorted();
    assert(sorted.front()->id==1&&sorted.back()->id==6);
    Log l;l.add("first");Log second=l;second.add("second");assert(l.size()==1);
}
static void graph(){
    for(int r=5;r<=20;++r)for(int c=5;c<=20;++c){
        Warehouse w(r,c);
        Warehouse seeded=w;seeded.addDefaultObstacles();assert(seeded.color&&std::count(seeded.blocked.begin(),seeded.blocked.end(),1)==2);
        assert(int(w.slots.size())==4*((r-1)/3)*((c-1)/3));
        for(const Slot& s:w.slots){
            vector<int> path=w.entry.path(s.access);assert(path.front()==w.entrance()&&path.back()==s.access&&int(path.size())==s.dist+1);
            int prev=path.front();
            for(int cell:path){assert(w.index[cell]<0&&std::abs(prev/c-cell/c)+std::abs(prev%c-cell%c)<=1);prev=cell;}
        }
    }
    Warehouse w;int slot=w.index[44];int access=w.slots[slot].access;
    assert(access==43||access==34);
    w.blocked[access]=1;w.refresh();assert(w.slots[slot].access!=access);
    w.blocked[w.slots[slot].access]=1;rejected([&]{w.refresh();});
}
static void inventory(){
    Warehouse w;Product p=box(123);p.qty=45;int j=w.recommend(p,45);w.place(p,j);
    assert(w.recommend(*w.products.find(123),46)==-1);
    int k=(j+1)%w.slots.size();w.slots[k].shelf.grams=200000;w.slots[k].shelf.dim[0]=1200;
    assert(w.recommend(*w.products.find(123),46)==k);p.qty=46;w.place(p,k);
    assert(!w.slots[j].id&&w.slots[k].id==123&&!w.ship(123,47));
    assert(w.ship(123,46)&&!w.slots[k].id&&w.products.find(123)->slot==-1);
    p=*w.products.find(123);p.qty=2;w.place(p,w.recommend(p,2));assert(w.products.find(123)->requests==1&&p.shipped==46);
    Warehouse full(5,5);for(size_t i=0;i<full.slots.size();++i)full.place(box(i+1),i);
    assert(full.recommend(box(100),1)<0);
}
static void matching(){
    Warehouse w(5,5);
    for(Slot& s:w.slots)s.shelf.dim={1,1,1};
    w.slots[0].shelf.dim={900,100,100};w.slots[1].shelf.dim={200,200,100};
    Product a=box(1,{100,100,100}),b=box(2,{800,100,100});
    w.place(a,1);w.place(b,0);
    Plan plan=layout(w,Policy::Arrival);assert(plan[0]==2&&plan[1]==1);
    w.slots[0].shelf.dim={700,200,200};rejected([&]{layout(w);});
    Warehouse x;auto order=x.byDistance();a.frequency=20;b.frequency=2;
    x.place(a,order.back());x.place(b,order.front());Plan best=partial(x);
    // Only the occupied near shelf can accept a. This forces a swap.
    for(Slot& s:x.slots)if(!s.id)s.shelf.dim={1,1,1};
    best=partial(x);assert(best[order.front()]==1&&best[order.back()]==2);
    x.ship(2,1);best=partial(x);assert(best[order.front()]==1&&!best[order.back()]);
    applyPlan(x,best);assert(partial(x)==current(x));
}
// Independent check for small orders: enumerate every reachable pickup face.
static int shortestForOrder(const Warehouse& w,const vector<int>& ids,size_t i,int at){
    Paths paths=w.bfs(at);
    if(i==ids.size())return paths.dist[w.entrance()];
    int shelf=w.slots[w.products.find(ids[i])->slot].cell;
    int best=std::numeric_limits<int>::max();
    for(int cell:{shelf-w.cols,shelf+w.cols,shelf-1,shelf+1}){
        if(paths.dist[cell]>=0)
            best=std::min(best,paths.dist[cell]+shortestForOrder(w,ids,i+1,cell));
    }
    return best;
}
static void receiptPlacement(){
    Warehouse w(5,5);
    for(Slot& slot:w.slots)slot.shelf={{100,100,100},2000};
    w.slots[0].shelf={{300,100,100},8000};
    w.slots[1].shelf={{100,100,100},4000};
    Product small=box(701,{100,100,100}),longBox=box(702,{300,100,100});
    w.place(small,0);
    Product untouched=box(703,{100,100,100});w.place(untouched,2);
    // The new long box only fits slot 0. Slot 1 has room for one small box,
    // so use a stackable two-layer shelf there for the restocked product.
    w.slots[1].shelf.dim[2]=200;
    longBox.qty=0;
    vector<ReceiptLine> lines{{*w.products.find(701),1},{longBox,1}};
    stageReceipt(w,lines);
    assert(w.products.find(701)->qty==2&&w.products.find(701)->slot==1);
    assert(w.products.find(702)->qty==1&&w.products.find(702)->slot==0);
    assert(w.slots[0].id==702&&w.slots[1].id==701&&w.slots[2].id==703);
}
static void routesAndPlans(){
    Warehouse w=sample();string original=snapshot(w);
    assert(w.slots.size()==36&&w.products.size()==12);
    Plan one=partial(w),all=layout(w);assert(planCost(w,one)<w.cost()&&planCost(w,all)<=planCost(w,one));
    I brute=w.cost();Plan a=current(w);
    for(size_t i=0;i<a.size();++i)for(size_t j=i+1;j<a.size();++j){
        std::swap(a[i],a[j]);bool ok=true;
        for(size_t k:{i,j})if(a[k]){const Product& p=*w.products.find(a[k]);ok&=p.qty<=capacity(p,w.slots[k].shelf).k;}
        if(ok)brute=std::min(brute,planCost(w,a));
        std::swap(a[i],a[j]);
    }assert(brute==planCost(w,one));
    auto in=tour(w,{101,107,103,112},false),nn=tour(w,{101,107,103,112},true);
    for(Tour* t:{&in,&nn}){assert(t->total==std::accumulate(t->legs.begin(),t->legs.end(),0)&&int(t->cells.size())==t->total+1);}
    vector<int> sampleIds{101,102,103,104};
    do{
        Tour t=tour(w,sampleIds,false);
        assert(t.ids==sampleIds&&t.total==shortestForOrder(w,sampleIds,0,w.entrance()));
    }while(std::next_permutation(sampleIds.begin(),sampleIds.end()));
    cout<<"sample current="<<w.cost()<<" partial="<<brute<<" full="<<planCost(w,all)<<" arrival="<<planCost(w,layout(w,Policy::Arrival))
        <<" random42="<<planCost(w,layout(w,Policy::Random))<<" tour="<<in.total<<'/'<<nn.total<<'\n';
    assert(snapshot(w)==original);
    Warehouse same;int first=-1,second=-1;
    for(size_t i=0;i<same.slots.size();++i)for(size_t j=i+1;j<same.slots.size();++j)
        if(same.slots[i].access==same.slots[j].access){first=i;second=j;}
    assert(second>=0);same.place(box(1),first);same.place(box(2),second);assert(tour(same,{2,1},true).legs[1]==0);
    bool worse=false;
    for(int a=101;a<=112&&!worse;++a)for(int b=a+1;b<=112&&!worse;++b)for(int c=101;c<=112&&!worse;++c)if(a!=c&&b!=c){
        vector<int> ids{a,c,b};worse=tour(w,ids,true).total>tour(w,ids,false).total;
    }
    // A synthetic layout gives an independent counterexample if the sample has none.
    if(!worse){
        Warehouse grid;for(int i=0;i<int(grid.slots.size());++i)grid.place(box(i+1),i);
        std::mt19937 rng(17);vector<int> ids(grid.slots.size());std::iota(ids.begin(),ids.end(),1);
        for(int i=0;i<500&&!worse;++i){std::shuffle(ids.begin(),ids.end(),rng);vector<int> picks(ids.begin(),ids.begin()+5);worse=tour(grid,picks,true).total>tour(grid,picks,false).total;}
    }assert(worse);
    comparison(w);
    Warehouse large(20,20);
    for(int j=0;j<int(large.slots.size());++j){
        Product p=box(j+1);p.frequency=(j*17)%101;large.place(p,j);
    }
    auto begin=std::chrono::steady_clock::now();
    Plan full=layout(large);
    auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now()-begin);
    vector<I> scores;for(const Product* p:large.products.ordered())scores.push_back(p->score());
    std::sort(scores.rbegin(),scores.rend());I optimum=0;
    vector<int> distances=large.byDistance();
    for(size_t i=0;i<scores.size();++i)optimum+=scores[i]*large.slots[distances[i]].dist;
    assert(planCost(large,full)==optimum);
    cout<<"20x20 layout: "<<full.size()<<" occupied shelves, "<<elapsed.count()<<" us\n";
}
static void simulationAndStorage(){
    Warehouse legacy(10,10,{},Warehouse::Geometry::LegacyRows);legacy.place(box(1),legacy.index[13]);
    string old=snapshot(legacy);std::istringstream legacyInput(old);Warehouse restored=storage::read(legacyInput);
    assert(restored.slots.size()==36&&restored.products.find(1)->qty==1);
    assert(snapshot(restored).starts_with("WAREHOUSE_V4"));
    Warehouse w=sample(),copy=w;SimResult r=simulate(w,100,42,1,0),s=simulate(copy,100,42,1,0);
    assert(r.success==s.success&&snapshot(w)==snapshot(copy)&&r.success+r.failed==100&&r.failed>0);
    I successful=0,shipped=0;for(const Product* p:w.products.ordered()){successful+=p->requests;shipped+=p->shipped;}
    assert(successful==r.success&&shipped==r.units);
    cout<<"100 orders seed42 success="<<r.success<<" fail="<<r.failed<<" units="<<r.units<<" distance="<<r.travel<<'\n';
    for(int mode:{2,3}){Warehouse t=sample();assert(simulate(t,10,42,mode,101).attempts.size()==12);}
    w.log.add("quoted \"name\" and spaces");w.blocked[60]=1;w.refresh();w.threshold=11;w.color=true;
    string saved=snapshot(w);std::istringstream stream(saved);Warehouse loaded=storage::read(stream);
    assert(snapshot(loaded)==saved&&loaded.entry.dist==w.entry.dist&&loaded.cost()==w.cost());
    for(string invalid:{"WAREHOUSE_V2", "WAREHOUSE_V3\n21 21", "WAREHOUSE_V3\n10 10 5 1 100 100 100 0"})
        rejected([&]{std::istringstream i(invalid);storage::read(i);});
    auto bad=[](Warehouse& t){rejected([&]{std::istringstream in(snapshot(t));storage::read(in);});};
    Warehouse t=sample();t.products.find(101)->slot=t.products.find(102)->slot;bad(t);
    t=sample();t.slots[t.products.find(101)->slot].shelf.grams=1;bad(t);
    t=sample();t.blocked[t.entrance()]=1;bad(t);
    t=sample();t.products.find(101)->id=102;bad(t);
    t=sample();t.products.find(101)->requests=1000000001;bad(t);
    for(string suffix:{" garbage"," END"})rejected([&]{std::istringstream i(saved+suffix);storage::read(i);});
}
int main(){
    structures();capacities();graph();inventory();matching();receiptPlacement();routesAndPlans();simulationAndStorage();
    cout<<"PASS: 자료구조, 단위/수용량, 격자 256종, 입출고, 매칭, 경로, 시뮬레이션, 저장 검증\n";
}
