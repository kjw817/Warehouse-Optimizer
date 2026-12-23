#pragma once
#include "console.hpp"
inline void shelfRoute(const Warehouse& w,const Slot& s,const string& destination,const char* stopLabel){
    cout<<"입구 → "<<destination<<" | 편도 "<<s.dist<<"칸 · 왕복 "<<2*s.dist<<"칸\n\n";
    mapView(w,w.entry.path(s.access),{s.cell},{s.access},stopLabel);
}
inline void listCatalog(){
    for(const Product& p:catalog())cout<<p.id<<' '<<p.name<<' '<<p.category<<" | "<<dims(p.dim)<<' '<<p.grams/1000.0<<" kg | 적층/회전 "<<p.stack<<'/'<<p.rotate<<" 기본 "<<p.qty<<"개 예상 "<<p.frequency<<'\n';
}
inline void packageInput(Product& p){
    p.dim=dimensions();p.grams=number("개당 무게(kg)",1,10000000,3);
    p.stack=yes("적층 가능");p.rotate=yes("회전 가능");p.frequency=number("예상 출고 빈도",0,1000000000);
}
inline string receive(Warehouse& w,bool fromCatalog){
    if(fromCatalog)listCatalog();
    int id=positiveOrBack("상품 ID",fromCatalog?101:1,fromCatalog?116:999999);
    Product p;const Product* old=w.products.find(id);
    if(old)p=*old;
    int defaultQty=-1;
    if(fromCatalog){
        Product item=catalog()[id-101];defaultQty=item.qty;
        if(old)require(p.name==item.name&&p.category==item.category&&p.dim==item.dim&&p.grams==item.grams&&p.stack==item.stack&&p.rotate==item.rotate,"카탈로그 ID가 기존 상품과 충돌합니다. 새 ID로 등록하세요.");
        else{p=item;p.qty=0;}
    }else if(!old){p.id=id;p.name=nameInput("이름");p.category=nameInput("카테고리");}
    if(old){section("기존 상품 정보");detail(w,*old);}
    int added=number(defaultQty<0?"입고 수량":"입고 수량 (Enter 기본 "+std::to_string(defaultQty)+")",1,1000000,0,defaultQty,true);
    require(p.qty<=1000000-added,"재고 상한 초과");
    if(!old&&!fromCatalog){
        packageInput(p);
    }
    int j=w.recommend(p,p.qty+added);
    if(j<0){
        int empty=0,shape=0,weight=0;
        for(const Slot& s:w.slots)if(!s.id){++empty;Fit f=capacity(p,s.shelf);shape+=f.space<p.qty+added;weight+=f.load<p.qty+added;}
        throw std::runtime_error("빈 선반 "+std::to_string(empty)+"개, 공간·치수 부족 "+std::to_string(shape)+"개, 하중 부족 "+std::to_string(weight)+"개. 선반 설정을 확인하세요.");
    }
    section("입고 추천 결과");
    string before=w.location(p.slot);
    cout<<p.name<<" "<<dims(p.dim)<<" "<<before<<" → "<<w.location(j)<<" 거리 "<<w.slots[j].dist<<" | "<<(p.slot==j?"기존 위치 유지":p.score()>=15?"고빈도: 가까운 구역 우선":p.score()>=5?"중빈도: 중간 구역 우선":"저빈도: 먼 구역 우선")<<'\n';
    p.qty+=added;fitInfo(p,w.slots[j].shelf);
    section("예상 입고 경로");
    shelfRoute(w,w.slots[j],w.location(j)+" 선반","내려놓는 위치");
    if(!yes("입고 적용"))throw Back{};
    w.place(p,j);return "입고 "+std::to_string(id)+" "+p.name+" +"+std::to_string(added)+" "+before+" → "+w.location(j);
}
inline void search(const Warehouse& w){
    int mode=number("1 ID  2 이름  3 부분 이름  4 카테고리  5 카테고리별 집계",1,5);
    if(mode==1){const Product* p=w.products.find(number("ID",1,999999));section("검색 결과");require(p,"미등록 ID");detail(w,*p);return;}
    string key=mode==5?"":nameInput("검색어");int found=0;
    section("검색 결과");
    vector<string> categories;vector<I> totals;
    for(const Product* p:w.products.sorted()){
        if(mode==5){
            auto it=std::find(categories.begin(),categories.end(),p->category);
            if(it==categories.end()){categories.push_back(p->category);totals.push_back(p->qty);}
            else totals[it-categories.begin()]+=p->qty;
            cout<<p->category<<" | "<<p->id<<' '<<p->name<<" "<<p->qty<<"개\n";
        }else if((mode==2&&p->name==key)||(mode==3&&p->name.find(key)!=string::npos)||(mode==4&&p->category==key)){detail(w,*p);++found;}
    }
    if(mode==5)for(size_t i=0;i<totals.size();++i)cout<<categories[i]<<" 총 "<<totals[i]<<"개\n";
    if(!found&&categories.empty())cout<<"검색 결과 없음\n";
}
inline const Product& active(const Warehouse& w,int id){const Product* p=w.products.find(id);require(p&&p->qty,"미등록 또는 품절 상품");return *p;}
inline void single(const Warehouse& w,const Product& p){
    section("단일 수집 경로");
    shelfRoute(w,w.slots[p.slot],std::to_string(p.id)+" "+p.name,"수집 위치");
}
inline void showCollection(const Warehouse& w,const vector<int>& ids,bool receiving=false){
    Tour input=tour(w,ids,false),nn=tour(w,ids,true);
    auto show=[](const Tour& t){
        cout<<"입구";for(int id:t.ids)cout<<" → "<<id;
        cout<<" → 입구 | 총 "<<t.total<<"칸\n";
    };
    section(receiving?"입고서 예상 경로":"다중 수집 경로");
    cout<<"입력 순서   ";show(input);cout<<"최근접 순서 ";show(nn);
    const Tour& best=nn.total<=input.total?nn:input;
    cout<<"입력 대비 최근접 절감 "<<input.total-nn.total<<" ("<<percent(input.total,nn.total)<<"%), "
        <<(nn.total==input.total?"거리 동일 · 최근접 순서 지도":nn.total<input.total?"추천 최근접":"추천 입력 순서")<<'\n';
    vector<int> targets;
    for(int id:ids)targets.push_back(w.slots[w.products.find(id)->slot].cell);
    mapView(w,best.cells,targets,best.pickups,receiving?"내려놓는 위치":"수집 위치");
}
struct ReceiptLine{Product original;int added;};

// The caller owns a fresh preview. Release only the slots of products on this receipt.
inline void stageReceipt(Warehouse& preview,const vector<ReceiptLine>& lines){
    vector<const Product*> items;
    vector<vector<int>> candidates;
    int registrations=preview.products.size();
    for(const ReceiptLine& line:lines){
        const Product& p=line.original;
        if(!preview.products.find(p.id))++registrations;
        require(registrations<=Products::limit,"등록 상품 수 상한 초과: "+std::to_string(p.id));
        if(p.slot>=0)preview.slots[p.slot].id=0;
    }
    for(const ReceiptLine& line:lines){
        const Product& p=line.original;
        require(line.added>0&&line.added<=1000000-p.qty,"상품 "+std::to_string(p.id)+" 재고 수량 범위 초과");
        items.push_back(&p);
        candidates.push_back(preview.receiptCandidates(p,p.qty+line.added));
    }
    vector<int> owners=Matching().match(std::move(candidates),items,preview.slots.size());
    vector<int> destinations(lines.size());
    for(size_t j=0;j<owners.size();++j)if(owners[j]>=0)destinations[owners[j]]=j;
    // All old slots have already been released, including slots used in swaps.
    for(const ReceiptLine& line:lines){
        Product* old=preview.products.find(line.original.id);
        if(old)old->slot=-1;
    }
    for(size_t i=0;i<lines.size();++i){
        Product p=lines[i].original;p.qty+=lines[i].added;
        preview.place(p,destinations[i]);
    }
}
inline string receiveOrder(Warehouse& draft){
    vector<ReceiptLine> lines;
    section("입고서 작성");
    cout<<"같은 ID를 다시 입력하면 수량을 수정합니다. 수량 0은 항목 삭제, ID 0은 미리보기입니다.\n";
    for(;;){
        int id=number("상품 ID (0 입고서 확인)",0,999999);
        if(id){
            auto it=std::find_if(lines.begin(),lines.end(),[&](const ReceiptLine& l){return l.original.id==id;});
            const Product* old=draft.products.find(id);
            if(it!=lines.end())cout<<it->original.name<<" | 입고서에 담은 수량 "<<it->added<<"개\n";
            else if(old)cout<<old->name<<" | 현재 재고 "<<old->qty<<"개\n";
            int qty=number("입고 수량 (0 항목 제외)",0,1000000-(old?old->qty:0));
            if(!qty){if(it!=lines.end())lines.erase(it);continue;}
            if(it!=lines.end()){it->added=qty;continue;}
            Product p;
            if(old)p=*old;
            else if(id>=101&&id<=116&&yes("카탈로그의 "+catalog()[id-101].name+" 정보 사용")){
                p=catalog()[id-101];p.qty=0;
            }else{
                p.id=id;p.name=nameInput("이름");p.category=nameInput("카테고리");packageInput(p);
            }
            lines.push_back({p,qty});continue;
        }
        if(lines.empty()){cout<<"입고서가 비어 있습니다.\n";throw Back{};}
        Warehouse preview=draft;
        try{stageReceipt(preview,lines);}
        catch(const std::runtime_error& e){cout<<e.what()<<" ID를 다시 입력해 수량을 수정하거나 0개로 제외하세요.\n";continue;}
        section("입고서 미리보기");
        vector<int> ids;I units=0;string details;
        for(const ReceiptLine& line:lines){
            const Product& p=*preview.products.find(line.original.id);
            cout<<p.id<<' '<<p.name<<" | 입고 "<<line.added<<"개 | 재고 "<<line.original.qty<<" → "<<p.qty
                <<"개 | "<<draft.location(line.original.slot)<<" → "<<preview.location(p.slot)<<'\n';
            ids.push_back(p.id);units+=line.added;
            details+=" "+std::to_string(p.id)+"(+"+std::to_string(line.added)+")";
        }
        showCollection(preview,ids,true);
        string note="입고서 일괄 입고 "+std::to_string(ids.size())+"종 "+std::to_string(units)+"개";
        cout<<note<<'\n';
        for(;;){
            string choice=line("입고서 전체 적용 [Y 승인 / E 수량 수정 / N 취소]");
            if(choice=="n"||choice=="N")throw Back{};
            if(choice=="e"||choice=="E")break;
            if(choice=="y"||choice=="Y"){draft=std::move(preview);return note+details;}
            cout<<"Y, E 또는 N을 입력하세요.\n";
        }
    }
}
inline void routes(const Warehouse& w){
    if(number("1 단일  2 다중",1,2)==1){single(w,active(w,number("ID",1,999999)));return;}
    vector<int> ids;
    for(;;){int id=number("수집 ID (0 입력 완료)",0,999999);if(!id)break;
        const Product* p=w.products.find(id);
        if(!p||!p->qty){cout<<"미등록 또는 품절, 다시 입력하세요.\n";continue;}
        if(std::find(ids.begin(),ids.end(),id)!=ids.end()){cout<<"중복 제외\n";continue;}
        ids.push_back(id);
    }
    require(!ids.empty(),"빈 수집 목록");showCollection(w,ids);
}
inline string shipOrder(Warehouse& draft){
    vector<int> ids;
    vector<int> quantities;
    section("주문서 작성");
    cout<<"상품별 ID와 수량을 입력하세요. 같은 ID를 다시 입력하면 수량을 수정합니다.\n";
    for(;;){
        int id=number("상품 ID (0 주문서 확인)",0,999999);
        if(!id)break;
        const Product* p=draft.products.find(id);
        if(!p||p->qty==0){cout<<"미등록 또는 품절 상품입니다. 다른 ID를 입력하세요.\n";continue;}
        auto it=std::find(ids.begin(),ids.end(),id);
        cout<<p->name<<" | 현재 재고 "<<p->qty<<"개";
        if(it!=ids.end())cout<<" | 주문 수량 "<<quantities[it-ids.begin()]<<"개";
        cout<<'\n';
        int qty=positiveOrBack("주문 수량",1,p->qty);
        if(it==ids.end()){ids.push_back(id);quantities.push_back(qty);}
        else quantities[it-ids.begin()]=qty;
    }
    if(ids.empty()){cout<<"주문서가 비어 있습니다.\n";throw Back{};}
    showCollection(draft,ids);
    section("주문서 출고 미리보기");
    I units=0;
    for(size_t i=0;i<ids.size();++i){
        const Product& p=*draft.products.find(ids[i]);
        cout<<p.id<<' '<<p.name<<" | 출고 "<<quantities[i]<<"개 | 재고 "<<p.qty<<" → "<<p.qty-quantities[i]<<"개\n";
        units+=quantities[i];
    }
    string note="주문서 일괄 출고 "+std::to_string(ids.size())+"종 "+std::to_string(units)+"개";
    cout<<note<<'\n';
    if(!yes("주문서 전체 출고"))throw Back{};
    for(size_t i=0;i<ids.size();++i){
        require(draft.ship(ids[i],quantities[i]),"주문 재고 부족");
        note+=" "+std::to_string(ids[i])+"(-"+std::to_string(quantities[i])+")";
    }
    return note;
}
inline int cellInput(const Warehouse& w){
    int row=number("행 (1부터)",1,w.rows);int col=number("열 (1부터)",1,w.cols);return (row-1)*w.cols+col-1;
}
inline string changeShelf(Warehouse& w){
    int j=w.index[cellInput(w)];require(j>=0,"선반 좌표를 선택하세요");Slot& s=w.slots[j];Shelf next=shelfInput(false);
    if(next.dim==s.shelf.dim&&next.grams==s.shelf.grams){cout<<"현재 선반 규격과 같습니다.\n";return {};}
    section("선반 변경 미리보기");
    cout<<dims(s.shelf.dim)<<" / "<<s.shelf.grams/1000.0<<" kg → "<<dims(next.dim)<<" / "<<next.grams/1000.0<<" kg\n";
    if(s.id){
        Product& p=*w.products.find(s.id);fitInfo(p,s.shelf);fitInfo(p,next);require(p.qty<=capacity(p,next).k,"기존 재고 수용 불가");
        cout<<"사용 "<<volume(p.dim)*p.qty/1e6<<" L, "<<I(p.grams)*p.qty/1000.0<<" kg\n";
    }else cout<<"빈 선반: 사용 0, 잔여 "<<volume(next.dim)/1e6<<" L, "<<next.grams/1000.0<<" kg\n";
    if(!yes("선반 변경 적용"))throw Cancel{};
    s.shelf=next;return "선반 설정 "+w.location(j)+" "+dims(next.dim);
}
inline string obstacle(Warehouse& w){
    mapView(w);
    int c=cellInput(w);require(w.index[c]<0&&c!=w.entrance(),"입구/선반에는 설치할 수 없습니다");
    I before=w.cost();vector<int> oldDistances;
    for(const Slot& s:w.slots)oldDistances.push_back(s.dist);
    w.blocked[c]=!w.blocked[c];w.refresh();section("장애물 변경 미리보기");
    for(const Product* p:w.products.sorted())if(p->qty){
        const Slot& s=w.slots[p->slot];if(oldDistances[p->slot]!=s.dist){
            cout<<p->name<<" 거리 "<<oldDistances[p->slot]<<" → "<<s.dist<<'\n';single(w,*p);
        }
    }
    costs(before,w.cost());if(!yes("장애물 변경 적용"))throw Cancel{};
    return "장애물 "+string(w.blocked[c]?"설치 ":"제거 ")+w.label(c);
}
inline string reset(Warehouse& w){
    cout<<"초기화 시 현재 재고·이력·개별 선반·장애물이 삭제되고 저장 파일이 교체됩니다.\n";
    int mode=number("1 빈 창고  2 샘플  3 카탈로그 선택  4 기본 평가 창고 복원",1,4);
    Warehouse fresh;
    if(mode==4)fresh=sample();
    else{
        int r=number("행",5,20),c=number("열",5,20);fresh=Warehouse(r,c,shelfInput(true));fresh.addDefaultObstacles();
        if(mode==2){for(const Product& p:catalog()){if(p.id>112)break;int j=fresh.recommend(p,p.qty);
            if(j>=0)fresh.place(p,j);else cout<<"제외 "<<p.name<<" 전체 수량을 수용할 빈 선반 없음\n";}}
        if(mode==3)while(yes("카탈로그 상품 추가")){
            try{receive(fresh,true);}catch(const std::runtime_error& e){cout<<e.what()<<'\n';}
        }
    }
    section("초기화 미리보기");
    cout<<fresh.rows<<"×"<<fresh.cols<<" 등록 "<<fresh.products.size()<<"종\n";
    if(!yes("초기화 적용"))throw Cancel{};
    w=std::move(fresh);return "창고 초기화";
}
inline string resizeWarehouse(Warehouse& w){
    cout<<"새 구조에서 장애물과 개별 선반 규격은 초기화됩니다.\n";
    int r=number("행",5,20),c=number("열",5,20);Warehouse next(r,c,shelfInput(true));next.addDefaultObstacles();
    next.products=w.products;next.log=w.log;next.threshold=w.threshold;next.color=w.color;
    Plan a=layout(next);section("크기 변경 미리보기");movement(w,next,a);applyPlan(next,a);
    if(!yes("크기 변경 적용"))throw Cancel{};
    w=std::move(next);return "크기 변경 "+std::to_string(r)+"×"+std::to_string(c);
}
