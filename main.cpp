#include "actions.hpp"
#include "storage.hpp"

struct CommandInfo{const char *name,*summary,*help,*example;};
static constexpr std::array<CommandInfo,21> commands{{
    {"종료","프로그램 끝내기","미저장 변경이 있으면 저장 후 종료, 저장 없이 종료, 계속 중 하나를 선택합니다.","저장되지 않은 변경이 표시되면 1로 저장 후 종료하거나 3으로 계속 작업하세요. 저장이 끝난 상태에서는 0으로 바로 종료합니다."},
    {"현황","지도·재고·사용률 보기","지도와 창고 요약 아래에 상품 목록이 나옵니다. 상품 ID로 상세 정보를 보고 0으로 돌아갑니다.","지도에서 [101]은 상품 101의 선반, #은 장애물입니다. 목록에서 ID를 입력하면 남은 공간뿐 아니라 하중과 회전을 반영한 추가 입고 가능 수량도 확인할 수 있습니다."},
    {"입고","단일 상품 또는 입고서로 입고","1 단일 상품은 ID와 수량을 입력하고 추천 선반을 승인합니다. 2 입고서는 여러 상품을 담고 ID 0으로 선반·재고·이동 경로를 확인합니다. @는 내려놓는 위치입니다.","전체 수량이 현재 선반에 들어가는지 검사합니다. 입고서에서 같은 ID를 다시 고르면 수량을 수정하고, 수량 0은 그 항목을 제외합니다. 미리보기에서 E로 수정하거나 Y로 전체 승인합니다. 실행 취소 한 번으로 입고서 전체를 복원합니다."},
    {"검색","ID·이름·분류로 찾기","ID, 이름 전체 또는 일부, 카테고리로 검색하거나 카테고리별 재고 합계를 확인합니다.","이름 일부를 알고 있다면 ‘부분 이름’을 선택해 케이블처럼 입력하세요. 품절된 상품도 검색되며, 카테고리별 집계에서는 같은 분류의 재고 합계를 볼 수 있습니다."},
    {"출고","단일 상품 또는 주문서로 출고","1 단일 상품은 한 ID의 수량을 출고합니다. 2 주문서는 여러 ID와 수량을 담습니다. 주문서에서 같은 ID를 다시 고르면 앞서 담은 수량을 바꿉니다.\n주문서 ID 입력에서 0을 누르면 수집 순서·지도와 출고 후 재고가 나옵니다. @는 물건을 꺼낼 통로입니다. Y를 눌러야 전체 재고에 반영됩니다.","예: 주문서에서 102 → 3 → 103 → 2 → 0은 상품 102를 3개, 103을 2개 담습니다. 작성 중 / 또는 승인 단계에서 N으로 취소할 수 있습니다. 실행 취소 한 번이면 주문서 전체가 복구됩니다."},
    {"수집 경로","상품까지 이동 경로 보기","단일 ID는 최단 경로를 표시합니다. 여러 ID는 0으로 입력을 마치면 입력 순서와 최근접 순서의 왕복 거리를 비교합니다.","다중 수집에서는 101, 107, 103을 차례로 입력하고 0으로 마칩니다. 같은 ID는 한 번만 방문하며, 마지막에는 입구로 돌아옵니다. 경로 조회는 재고를 변경하지 않습니다."},
    {"재배치","이동 비용을 줄일 배치 추천","부분은 한 쌍의 이동 또는 교환을, 전체는 모든 상품의 배치를 검토합니다. 예상 절감량을 보고 승인하면 적용됩니다.","부분 추천은 한 상품의 빈 선반 이동이나 두 상품의 교환을 검사합니다. 전체 추천은 선반별 수용량을 만족하는 배치를 찾습니다. 절감량이 양수일 때만 승인할 수 있습니다."},
    {"성능 비교","배치 비용과 검색 성능 비교","현재·입고순·무작위·빈도순 배치 비용과 순차 검색 및 BST의 비교 횟수와 시간을 확인합니다.","배치 비용은 상품별 수요 점수와 입구까지 편도 거리를 곱한 합입니다. 검색 비교에서는 같은 ID 질의로 순차 검색과 BST의 비교 횟수 및 실행 시간을 측정합니다."},
    {"크기 변경","재고를 유지하며 격자 변경","새 행·열과 선반 규격을 입력합니다. 전체 재고가 들어가면 배치를 확인하고 승인합니다. 개별 선반과 장애물은 초기화됩니다.","행·열은 각각 5~20입니다. 전체 재고를 새 2×2 선반에 배정할 수 있을 때만 승인할 수 있습니다. 새 구조에는 기본 장애물 2개를 배치합니다."},
    {"초기화","새 창고 만들기","지금 사용 중인 창고를 어떤 상태로 다시 시작할지 고릅니다.\n1 빈 창고: 원하는 크기와 선반 규격으로 만들고 상품은 직접 입고합니다.\n2 샘플 창고: 원하는 크기로 만든 뒤 들어가는 예시 상품을 자동으로 채웁니다.\n3 카탈로그 선택: 원하는 크기로 만들고 추천 목록에서 상품과 수량을 직접 고릅니다.\n4 기본 평가 창고 복원: 10×10 지도, 선반 36개, 샘플 12종, 장애물 2개가 있는 처음 상태로 돌아갑니다.","마지막 Y에서 기존 재고·배치·작업 기록을 교체하고 저장합니다. 그전에는 /로 취소할 수 있습니다. 적용 직후에는 5 → 4 실행 취소로 복원합니다. 상품은 유지하고 경로 색상과 장애물만 기본값으로 보려면 4 → 6 지도 기본값 적용을 선택하세요."},
    {"카탈로그","추천 상품 골라 입고","목록에서 ID를 고르고 수량을 입력합니다. Enter로 기본 수량을 선택할 수 있고, 승인 후 이어서 입고할 수 있습니다.","예를 들어 116을 고른 뒤 수량에서 Enter를 누르면 휴지의 추천 수량이 입력됩니다. ID나 수량 입력에서 0을 누르면 돌아갑니다. 이전에 승인한 입고 건은 유지됩니다."},
    {"저장","현재 상태를 파일에 기록","실행 폴더의 warehouse_save.txt에 재고·위치·설정·작업 기록을 저장합니다.","정상 변경은 자동 저장됩니다. 수동 저장은 현재 메모리 상태를 다시 기록할 때 사용합니다. 보호된 저장본 교체는 별도 승인 후 진행합니다."},
    {"불러오기","저장한 창고 복원","승인하면 파일을 검사한 뒤 현재 상태를 저장본으로 교체하고 세션의 실행 취소 기록을 비웁니다.","승인 전에 /로 돌아갈 수 있습니다. 형식, 상품 위치와 수용량, 선반 접근 가능성을 검사하고 성공했을 때만 현재 창고를 교체합니다."},
    {"시뮬레이션","가상 출고 주문 처리","요청 횟수, 주문 생성 번호, 주문 패턴을 입력합니다. 성공·실패 건수와 이동 거리를 확인하고 전체 적용 여부를 고릅니다.","예시로 요청 100, 주문 생성 번호 42, 균등 패턴을 선택하세요. 주문당 1~3개를 요청하며 부족한 주문은 실패합니다. 결과에서 N을 선택하면 시뮬레이션 전 재고를 유지합니다."},
    {"작업 기록","이전 작업 목록 보기","입출고·재배치·설정 변경 등 기록된 작업을 순번대로 조회합니다.","입고·출고 기록에는 상품과 수량 변화가, 재배치에는 비용 변화가 표시됩니다. 실행 취소한 작업은 기록에서도 제거되며 재실행하면 저장된 기록을 불러옵니다."},
    {"실행 취소","최근 변경 한 건 복원","승인하면 직전 변경 전 상태로 돌아가 자동 저장합니다. 이 세션에서 최근 10건까지 되돌릴 수 있습니다.","시뮬레이션도 한 작업으로 취급합니다. 복원된 상태는 자동 저장되며, 재실행하거나 저장본을 불러오면 이전 세션의 취소 목록은 비워집니다."},
    {"선반 설정","선반 규격과 하중 변경","행·열로 선반을 고르고 새 치수와 최대 하중을 입력합니다. 기존 재고가 들어가야 변경할 수 있습니다.","지도 좌표 R02C02는 행 2, 열 2입니다. 내부 치수는 cm, 최대 하중은 kg로 입력합니다. 이미 놓인 상품이 새 규격에 들어가지 않으면 변경을 거절합니다."},
    {"장애물","통로 막기 또는 열기","통로의 행·열을 고르면 장애물 설치 또는 제거를 검토합니다. 모든 선반에 접근할 수 있어야 적용됩니다.","지도에서 .은 설치할 통로, #은 제거할 장애물입니다. 예를 들어 기본 창고의 R03C04를 선택하면 기존 장애물을 제거합니다. 입구와 선반은 선택할 수 없습니다."},
    {"재고 부족","부족·품절 상품 확인","현재 기준 이하인 상품을 조회하고, 원하면 부족 알림의 기준 수량을 변경합니다.","기본 기준은 5개 이하입니다. 품절 상품은 수량 0으로 따로 표시합니다. 기준을 0으로 바꾸면 품절 상품만 표시됩니다."},
    {"색상","지도 경로 강조 전환","선택할 때마다 지도에 표시되는 경로와 목표의 ANSI 색상 강조가 켜지거나 꺼집니다.","새 창고에서는 색상 강조가 켜져 있습니다. 색상을 끄더라도 ^ v < >는 이동 방향, !는 목표 선반을 뜻합니다. 선택한 색상 설정은 창고와 함께 저장됩니다."},
    {"지도 기본값 적용","경로 색상 켜기와 장애물 보충","기존 상품과 선반 위치를 유지하면서 경로 강조를 켭니다. 장애물이 2개보다 적으면 접근 가능한 통로에 보충합니다.","먼저 변경된 지도를 보여줍니다. Y로 저장하거나 /로 돌아가세요. 이미 설치한 장애물은 그대로 유지됩니다."}
}};

struct MenuGroup{string name;vector<int> items;};
static const vector<MenuGroup> groups={
    {"상품 입출고 및 검색",{2,4,3,10,18}},
    {"수집 경로 및 배치 분석",{5,6,7,13}},
    {"창고 설정",{17,16,8,9,19,20}},
    {"저장 및 작업 기록",{11,12,14,15}}
};
static void printGroup(const MenuGroup& group){
    section(group.name);
    for(size_t i=0;i<group.items.size();++i){
        const CommandInfo& cmd=commands[group.items[i]];
        cout<<i+1<<". "<<cmd.name<<"  ·  "<<cmd.summary<<'\n';
    }
    cout<<"0. 메인 메뉴\n";
}
static void describe(int number,int id){
    section("도움말");
    cout<<"["<<number<<". "<<commands[id].name<<" 도움말]\n"<<commands[id].help<<'\n'<<commands[id].example<<'\n';
}
static int selectCommand(bool dirty,int& groupNumber){
    for(;;){
        if(!groupNumber){
            cout<<"\n========== WAREHOUSE OPTIMIZER =========="<<(dirty?" [미저장]":"")<<"\n1. 현황  ·  지도와 재고 요약\n";
            for(size_t i=0;i<groups.size();++i)cout<<i+2<<". "<<groups[i].name<<'\n';
            cout<<"0. 종료\n";
            string input=line("메뉴 선택 (번호? 자세한 도움말)");
            bool helpOnly=input.ends_with('?');if(helpOnly)input.pop_back();
            int n=decimal(input,0,0,groups.size()+1);
            if(n<2){
                if(helpOnly){describe(n,n);continue;}
                return n;
            }
            if(helpOnly){
                const MenuGroup& group=groups[n-2];printGroup(group);
                for(size_t i=0;i<group.items.size();++i)describe(i+1,group.items[i]);
                continue;
            }
            groupNumber=n;
        }
        const MenuGroup& group=groups[groupNumber-2];
        printGroup(group);
        for(;;){
            string input=line("작업 선택 (번호? 자세한 도움말)");
            bool helpOnly=input.ends_with('?');if(helpOnly)input.pop_back();
            int item;
            try{item=decimal(input,0,0,group.items.size());}
            catch(const std::runtime_error& e){cout<<e.what()<<'\n';continue;}
            if(!item){groupNumber=0;break;}
            int id=group.items[item-1];
            if(helpOnly){describe(item,id);continue;}
            section(commands[id].name);cout<<commands[id].summary<<'\n';
            return id;
        }
    }
}

class Session{
    Warehouse w;
    Stack<Warehouse> undo{10};
    const string file="warehouse_save.txt";
    bool protect=false,dirty=false;
    bool persist(bool manual){
        if(protect&&(!manual||!yes("손상/이전 버전 저장본을 현재 상태로 교체")))return false;
        try{storage::save(w,file);protect=false;dirty=false;cout<<"저장 완료\n";return true;}
        catch(const std::exception& e){dirty=true;cout<<"저장 실패 (메모리 상태 유지): "<<e.what()<<'\n';return false;}
    }
    string change(int menu,Warehouse& draft){
        switch(menu){
        case 2:
            if(positiveOrBack("1 단일 상품  2 입고서 일괄 입고",1,2)==2)return receiveOrder(draft);
            return receive(draft,false);
        case 10:return receive(draft,true);
        case 4:{
            if(positiveOrBack("1 단일 상품  2 주문서 일괄 출고",1,2)==2)return shipOrder(draft);
            const Product& p=active(draft,positiveOrBack("출고 ID",1,999999));
            int qty=positiveOrBack("출고 수량",1,p.qty);
            single(draft,p);string note="출고 "+std::to_string(p.id)+" "+p.name+" -"+std::to_string(qty)+" "+draft.location(p.slot);
            if(!yes("출고 적용"))throw Back{};
            draft.ship(p.id,qty);return note+" → "+draft.location(p.slot);
        }
        case 6:{
            bool one=number("1 부분  2 전체",1,2)==1;
            Plan a=one?partial(draft):layout(draft);section("재배치 추천 결과");
            if(planCost(draft,a)>=draft.cost()){cout<<"비용 개선 없음\n";throw Cancel{};}
            movement(draft,draft,a,one);if(!yes("재배치 적용"))throw Cancel{};
            I before=draft.cost();applyPlan(draft,a);return string(one?"부분":"전체")+" 재배치 비용 "+std::to_string(before)+" → "+std::to_string(draft.cost());
        }
        case 8:return resizeWarehouse(draft);
        case 9:return reset(draft);
        case 13:{
            int n=number("요청 횟수",1,1000),seed=number("주문 생성 번호 (예: 42, 같은 조건과 번호로 주문 재현)",0,2147483647);
            int mode=number("1 균등  2 예상 빈도 가중  3 특정 ID 집중",1,3);
            int focus=mode==3?number("집중 ID",1,999999):0;
            SimResult r=simulate(draft,n,seed,mode,focus);
            string result="시뮬레이션 성공 "+std::to_string(r.success)+" 실패 "+std::to_string(r.failed)+" 출고량 "+std::to_string(r.units);
            section("시뮬레이션 결과");
            cout<<result<<" 왕복 거리 "<<r.travel<<'\n';
            for(size_t i=0;i<r.ids.size();++i)cout<<r.ids[i]<<" 요청 "<<r.attempts[i]<<" 성공 "<<r.hits[i]<<'\n';
            low(draft);cout<<"전체 재배치 예상 ";costs(draft.cost(),planCost(draft,layout(draft)));
            if(!yes("시뮬레이션 전체 적용"))throw Cancel{};
            return result+" 주문 생성 번호 "+std::to_string(seed);
        }
        case 16:return changeShelf(draft);
        case 17:return obstacle(draft);
        case 18:{
            low(draft);if(!yes("부족 기준 변경"))throw Cancel{};
            int threshold=number("새 기준",0,1000000);
            if(threshold==draft.threshold){cout<<"현재 부족 기준과 같습니다.\n";return {};}
            draft.threshold=threshold;return "부족 기준 "+std::to_string(threshold);
        }
        case 19:draft.color=!draft.color;return string("ANSI 색상 ")+(draft.color?"ON":"OFF");
        case 20:
            if(draft.color&&std::count(draft.blocked.begin(),draft.blocked.end(),1)>=2){
                cout<<"지도 기본값이 이미 적용되어 있습니다.\n";
                return {};
            }
            draft.addDefaultObstacles();draft.color=true;mapView(draft);
            if(!yes("지도 기본값 적용"))throw Back{};
            return "지도 기본값 적용";
        default:throw std::logic_error("메뉴 오류");
        }
    }
    void commit(int menu){
        Warehouse draft=w;string note=change(menu,draft);
        if(note.empty())return;
        draft.log.add(note);
        undo.push(std::move(w),true);w=std::move(draft);dirty=true;section("작업 결과");cout<<note<<" 적용됨\n";persist(false);
    }
    bool dispatch(int menu){
        switch(menu){
        case 0:
            if(dirty){int choice=number("미저장: 1 저장 후 종료  2 저장 없이 종료  3 계속",1,3);
                if(choice==3||(choice==1&&!persist(true)))return true;}
            return false;
        case 1:status(w);break;
        case 3:search(w);break;
        case 5:routes(w);break;
        case 7:comparison(w);break;
        case 10:do{commit(menu);}while(yes("연속 입고"));break;
        case 11:section("저장 결과");persist(true);break;
        case 12:{
            if(!yes("현재 상태가 저장본으로 교체되고 Undo 기록이 초기화됩니다. 불러오기"))throw Cancel{};
            bool converted=false;
            try{Warehouse restored=storage::load(file,&converted);w=std::move(restored);}
            catch(...){protect=std::filesystem::exists(file);throw;}
            undo.clear();dirty=protect=converted;section("불러오기 결과");
            if(converted)cout<<"2×2 선반으로 전환했습니다. 수동 저장 전까지 기존 파일을 보호합니다.\n";
            cout<<"불러오기 완료\n";break;
        }
        case 14:
            if(!w.log.size())cout<<"작업 기록 없음\n";
            w.log.each([](int i,const string& s){cout<<i<<". "<<s<<'\n';});break;
        case 15:require(!undo.empty(),"취소할 작업 없음");
            if(!yes("직전 작업 실행 취소"))throw Cancel{};
            w=undo.pop();dirty=true;section("실행 취소 결과");cout<<"직전 상태 복원\n";persist(false);break;
        default:commit(menu);
        }
        return true;
    }
public:
    void run(){
        w=sample();
        if(std::filesystem::exists(file))try{w=storage::load(file,&protect);dirty=protect;cout<<"저장본 자동 복원\n";if(protect)cout<<"2×2 선반으로 전환했습니다. 수동 저장 전까지 기존 파일을 보호합니다.\n";}
        catch(const std::exception& e){protect=true;cout<<"저장본 보호: "<<e.what()<<". 샘플로 시작합니다.\n";}
        else cout<<"10×10 평가 창고를 생성했습니다.\n";
        int groupNumber=0;
        for(;;)try{
            activeHelp.clear();
            int command;
            try{command=selectCommand(dirty,groupNumber);}
            catch(const Back&){groupNumber=0;continue;}
            activeHelp="["+string(commands[command].name)+" 도움말]\n"+commands[command].help+"\n"+commands[command].example;
            try{if(!dispatch(command))return;}
            catch(const Back&){cout<<"이전 메뉴로 돌아갑니다.\n";continue;}
            groupNumber=0;
        }catch(const Cancel&){groupNumber=0;cout<<"취소됨\n";}
        catch(const End&){cout<<"입력 종료"<<(dirty?" (미저장 상태)":"")<<'\n';break;}
        catch(const std::exception& e){groupNumber=0;section("입력·작업 오류");cout<<"오류: "<<e.what()<<'\n';}
    }
};
int main(){try{Session app;app.run();}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
