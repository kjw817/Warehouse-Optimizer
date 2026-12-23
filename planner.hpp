#pragma once
#include "warehouse.hpp"
using Plan=vector<int>; // Slot index -> product ID, zero for empty.
inline Plan current(const Warehouse& w){
    Plan a;for(const Slot& s:w.slots)a.push_back(s.id);return a;
}
inline I planCost(const Warehouse& w,const Plan& a){
    I sum=0;for(size_t j=0;j<a.size();++j)if(a[j])sum+=w.products.find(a[j])->score()*w.slots[j].dist;
    return sum;
}
inline void applyPlan(Warehouse& w,const Plan& a){
    for(size_t j=0;j<a.size();++j){
        w.slots[j].id=a[j];if(a[j])w.products.find(a[j])->slot=j;
    }
}
inline Plan partial(const Warehouse& w){
    Plan a=current(w);vector<const Product*> items(a.size());
    for(const Product* p:w.products.ordered())if(p->qty)items[p->slot]=p;
    I best=0;int left=0,right=0;
    for(size_t i=0;i<a.size();++i)for(size_t j=i+1;j<a.size();++j){
        const Product *x=items[i],*y=items[j];
        I gain=((x?x->score():0)-(y?y->score():0))*(w.slots[i].dist-w.slots[j].dist);
        if(gain<=best||(x&&x->qty>capacity(*x,w.slots[j].shelf).k)||(y&&y->qty>capacity(*y,w.slots[i].shelf).k))continue;
        best=gain;left=i;right=j;
    }
    std::swap(a[left],a[right]);return a;
}
enum class Policy{Frequency,Arrival,Random};
class Matching{
    vector<vector<int>> choices;
    vector<int> owner;
    vector<char> seen;
    bool assign(int i,int fixed){
        for(int j:choices[i]){
            if(seen[j]||(owner[j]>=0&&owner[j]<fixed))continue;
            seen[j]=1;
            if(owner[j]<0||assign(owner[j],fixed)){owner[j]=i;return true;}
        }
        return false;
    }
public:
    vector<int> match(vector<vector<int>> candidates,const vector<const Product*>& items,size_t slots){
        choices=std::move(candidates);
        owner.assign(slots,-1);
        for(int pass=0;pass<2;++pass)for(int i=0;i<int(items.size());++i){
            if(pass)*std::find(owner.begin(),owner.end(),i)=-1;
            seen.assign(slots,0);
            require(assign(i,pass?i:0),"상품 "+std::to_string(items[i]->id)+" "+items[i]->name+" 포함 전체 수량을 배치할 수 없습니다. 선반 수·규격·하중을 확인하세요.");
        }
        return owner;
    }
    Plan solve(const Warehouse& w,Policy policy,unsigned seed){
        vector<const Product*> items;
        for(const Product* p:w.products.ordered())if(p->qty)items.push_back(p);
        require(items.size()<=w.slots.size(),"활성 종류가 슬롯 수 초과");
        vector<int> order(w.slots.size());std::iota(order.begin(),order.end(),0);
        if(policy==Policy::Frequency){
            order=w.byDistance();
            std::sort(items.begin(),items.end(),[](const Product* a,const Product* b){
                return a->score()!=b->score()?a->score()>b->score():a->id<b->id;
            });
        }else if(policy==Policy::Random){
            std::mt19937 rng(seed);std::shuffle(order.begin(),order.end(),rng);std::shuffle(items.begin(),items.end(),rng);
        }
        vector<vector<int>> candidates(items.size());
        for(size_t i=0;i<items.size();++i)for(int j:order)
            if(items[i]->qty<=capacity(*items[i],w.slots[j].shelf).k)candidates[i].push_back(j);
        match(std::move(candidates),items,order.size());
        Plan result(order.size());for(int j:order)if(owner[j]>=0)result[j]=items[owner[j]]->id;
        return result;
    }
};
inline Plan layout(const Warehouse& w,Policy policy=Policy::Frequency,unsigned seed=42){return Matching().solve(w,policy,seed);}
struct Tour{vector<int> ids,legs,cells,pickups;int total=0;};
inline Tour tour(const Warehouse& w,vector<int> ids,bool nearest){
    Tour t;
    vector<vector<int>> sides;
    for(int id:ids){
        const Product* p=w.products.find(id);require(p&&p->qty,"미등록 또는 품절 ID");
        int c=w.slots[p->slot].cell;
        vector<int> options;
        for(int n:{c-w.cols,c+w.cols,c-1,c+1})if(w.entry.dist[n]>=0)options.push_back(n);
        sides.push_back(options);
    }
    vector<int> order(ids.size());std::iota(order.begin(),order.end(),0);
    if(nearest){
        int at=w.entrance();
        for(size_t i=0;i<order.size();++i){
            Paths paths=w.bfs(at);size_t best=i;int distance=w.rows*w.cols+1,next=at;
            for(size_t j=i;j<order.size();++j)for(int cell:sides[order[j]]){
                int d=paths.dist[cell];
                if(d<distance||(d==distance&&ids[order[j]]<ids[order[best]])){
                    distance=d;best=j;next=cell;
                }
            }
            std::swap(order[i],order[best]);at=next;
        }
    }
    // Each layer is one stop. Keep the cheapest prefix ending at each pickup face.
    vector<vector<int>> stops{{w.entrance()}},parents(1);
    for(int i:order){stops.push_back(sides[i]);t.ids.push_back(ids[i]);}
    stops.push_back({w.entrance()});
    vector<int> costs{0};
    for(size_t i=1;i<stops.size();++i){
        vector<int> best(stops[i].size(),int(stops.size())*w.rows*w.cols),parent(best.size());
        for(size_t a=0;a<costs.size();++a){
            Paths paths=w.bfs(stops[i-1][a]);
            for(size_t b=0;b<best.size();++b){
                int d=costs[a]+paths.dist[stops[i][b]];
                if(d<best[b]){best[b]=d;parent[b]=a;}
            }
        }
        costs=std::move(best);parents.push_back(std::move(parent));
    }
    vector<int> route(stops.size());int face=0;
    for(size_t i=stops.size()-1;i>0;--i){route[i]=stops[i][face];face=parents[i][face];}
    route[0]=w.entrance();t.cells.push_back(route[0]);
    t.pickups.assign(route.begin()+1,route.end()-1);
    for(size_t i=1;i<route.size();++i){
        vector<int> path=w.bfs(route[i-1]).path(route[i]);
        t.cells.insert(t.cells.end(),path.begin()+1,path.end());
        t.legs.push_back(int(path.size())-1);t.total+=t.legs.back();
    }
    return t;
}
struct SimResult{int success=0,failed=0,units=0,travel=0;vector<int> ids,attempts,hits;};
inline SimResult simulate(Warehouse& w,int count,unsigned seed,int pattern,int focus){
    SimResult result;vector<double> weights;
    bool focused=false;
    for(const Product* p:w.products.sorted())if(p->qty){
        result.ids.push_back(p->id);focused|=p->id==focus;
        weights.push_back(pattern==2?p->frequency:1);
    }
    require(!weights.empty()&&(pattern!=3||focused),"활성 상품을 선택하세요");
    if(std::accumulate(weights.begin(),weights.end(),0.0)==0)std::fill(weights.begin(),weights.end(),1.0);
    std::mt19937 rng(seed);std::discrete_distribution<int> choose(weights.begin(),weights.end());
    std::uniform_int_distribution<int> quantity(1,3);
    struct Order{int i,qty;};
    Queue<Order> q(count);
    for(int i=0;i<count;++i){
        int ix=choose(rng);
        if(pattern==3&&std::bernoulli_distribution(0.8)(rng))ix=std::find(result.ids.begin(),result.ids.end(),focus)-result.ids.begin();
        q.push({ix,quantity(rng)});
    }
    result.attempts.resize(weights.size());result.hits.resize(weights.size());
    while(!q.empty()){
        Order o=q.pop();int id=result.ids[o.i];int slot=w.products.find(id)->slot;++result.attempts[o.i];
        if(w.ship(id,o.qty)){
            ++result.hits[o.i];++result.success;result.units+=o.qty;result.travel+=2*w.slots[slot].dist;
        }else ++result.failed;
    }
    return result;
}
