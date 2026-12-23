#!/usr/bin/env bash
set -eu
root=$(pwd)
scratch=$(mktemp -d "$root/.warehouse-test.XXXXXXXX")
trap 'rm -rf -- "$scratch"' EXIT
cd "$scratch"
run() { printf '%s\n' "$@" | "$root/warehouse" > output; }
expect() { grep -Fq -- "$1" output || { cat output; exit 1; }; }
unchanged() { cmp baseline warehouse_save.txt; }
absent() { if grep -Fq -- "$1" output; then cat output; exit 1; fi; }
run 1 0 0
expect '========== 창고 현황 =========='
expect '상세 조회할 상품 ID [1~999999] (0 뒤로)'
absent '등록되지 않은 ID'
expect 'E 입구'
expect '전체/사용/빈 슬롯 36/12/24'
grep -Eq '^ +C01 +C02 .*C10$' output
grep -Eq '^R01 +\.' output
grep -Eq '^R10 +\.' output
expect '충전기'
absent '적재 방향'
run 1 999999 101 0 0
expect '등록되지 않은 ID'
expect '적재 방향'
help_inputs=('0?' '1?')
counts=(5 4 6 4)
for g in 2 3 4 5; do
    help_inputs+=("$g")
    for ((n=1;n<=counts[g-2];n++)); do help_inputs+=("$n?"); done
    help_inputs+=(0)
done
run "${help_inputs[@]}" 0
test "$(grep -cE '^\[[1-6]\. .+ 도움말\]' output)" -eq 20
absent '========== 창고 현황 =========='
absent '저장 완료'
test ! -e warehouse_save.txt
run 5 1 0
expect '저장 완료'
cp warehouse_save.txt baseline
# Query-only commands and failure paths must not write or consume Undo.
run 2 3 2 'USB 케이블' 2 3 2 '없는 이름' 2 3 5 4 1 6 1 4 1 2 2 5 4 0
expect '102 USB 케이블 [전자기기]'
expect '검색 결과 없음'
expect '문구 총 130개'
expect '입구/선반에는 설치할 수 없습니다'
expect '취소할 작업 없음'
unchanged
run 3 1 1 107 0
expect '편도 0칸 · 왕복 0칸'
expect 'E@'
run 4 5 3 1 1 101 0
absent $'\033['
run 4 1 3 4 y 4 6 y 3 1 1 101 0
expect '장애물 제거 R03C04'
expect '지도 기본값 적용'
grep -Fq $'\033[36m' output
head -n 42 baseline > initial-map
head -n 42 warehouse_save.txt | cmp initial-map -
cp baseline warehouse_save.txt
run 2 4 113 '' y y 114 3 y n 0
run 1 113 114 0 0
expect '113 우산 [생활용품] 8개'
expect '114 물티슈 [생활용품] 3개'
cp baseline warehouse_save.txt
run 2 2 1 108 2 y 2 5 y 0 0
run 2 5 n 3 1 1 108 2 1 2 108 1 0 y 1 108 0 0
expect '품절 108 모니터 0개'
expect '미등록 또는 품절 상품'
expect '108 모니터 [전자기기] 1개'
expect '성공 요청 1 출고량 2'
cp baseline warehouse_save.txt
# Check that exactly the latest ten committed snapshots survive a stack wrap.
history=()
for i in {1..11}; do history+=(4 5); done
for i in {1..10}; do history+=(5 4 y); done
run "${history[@]}" 5 4 5 3 0
test "$(grep -c '직전 상태 복원' output)" -eq 10
expect '취소할 작업 없음'
expect '1. ANSI 색상 OFF'
cp baseline warehouse_save.txt
run 4 4 1 5 5 y y 1 3 4 1 42 1 3 2 2 0
expect '등록된 상품이 없습니다'
expect '활성 상품을 선택하세요'
expect '비용 개선 없음'
run 4 4 2 5 5 y y 1 0 0
expect '제외'
expect '전체/사용/빈 슬롯 4/4/0'
cp baseline warehouse_save.txt
run 4 3 20 20 y y 1 0 0
expect '전체/사용/빈 슬롯 144/12/132'
run 4 3 10 10 n 0.1 0.1 0.1 0.001 1 0 0
expect '배치할 수 없습니다'
expect '전체/사용/빈 슬롯 144/12/132'
cp baseline warehouse_save.txt
for pattern in '2' '3 101'; do
    read -ra parameters <<< "$pattern"
    run 3 4 1000 42 "${parameters[@]}" y 0
    expect '시뮬레이션 성공'
    cp warehouse_save.txt simulated
    cp baseline warehouse_save.txt
    run 3 4 1000 42 "${parameters[@]}" y 0
    cmp simulated warehouse_save.txt
    cp baseline warehouse_save.txt
done
run 3 4 100 42 1 n 0
expect '성공 79 실패 21 출고량 155 왕복 거리 1110'
unchanged
# End-to-end receipt, shipment, layout change, restart and history.
run 2 1 2 101 3 102 5 0 y 2 2 2 101 2 102 5 0 y 3 2 2 y 0
expect '전체 재배치 비용'
absent '오류:'
cp warehouse_save.txt combined
run 1 101 102 0 5 3 3 2 2 5 1 0
expect '101 충전기 [전자기기] 51개'
expect '102 USB 케이블 [전자기기] 80개'
expect '성공 요청 1 출고량 2'
expect '성공 요청 1 출고량 5'
expect '1. 입고서 일괄 입고'
expect '2. 주문서 일괄 출고'
expect '3. 전체 재배치'
expect '비용 개선 없음'
cmp combined warehouse_save.txt
cp baseline warehouse_save.txt
run 2 1 2 101 2 102 3 / 0 0
unchanged
run 2 1 2 101 2 102
expect '입력 종료'
unchanged
run 2 1 2 0 0 0
expect '입고서가 비어 있습니다'
unchanged
run 2 1 1 101 1 n 0 0
expect '========== 예상 입고 경로 =========='
expect '선반 | 편도 13칸 · 왕복 26칸'
expect '@ 내려놓는 위치'
expect '![101]'
unchanged
run 2 4 116 '' n 0 0
expect '========== 예상 입고 경로 =========='
expect '![]'
unchanged
run 3 1 2 101 102 103 0 0
grep -Fxq '========== 다중 수집 경로 ==========' output
expect '103 → 102 → 101 → 입구 | 총 34칸'
absent '@R'
absent '-('
expect '출발 R06C01 →'
sed -E 's/\x1B\[[0-9;]*m//g' output > plain
grep -Eq '^R06 +E ' plain
grep -Eq '^R07 +S ' plain
grep -Eq '^R05 +F ' plain
expect '거리 동일'
grep -Eq '^R08.*@' output
run 3 1 2 102 103 104 0 0
sed -E 's/\x1B\[[0-9;]*m//g' output > plain
grep -Eq '^R05 +@S/F ' plain
run 3 1 2 104 102 103 0 0
expect '입력 순서'
run 2 2 1 '?' 107 '?' 2 '?' n 0 0
test "$(grep -cF '[출고 도움말]' output)" -eq 3
expect '출고 적용'
unchanged
run 4 4 '?' / 0 0
expect '1 빈 창고:'
expect '2 샘플 창고:'
expect '3 카탈로그 선택:'
expect '4 기본 평가 창고 복원:'
unchanged
run 2 1 0 2 1 107 1 n 1 1 107 / 0 0
expect '이전 메뉴로 돌아갑니다.'
unchanged
run 2 1 1 101 1000001 / 0 0
expect '최댓값은 1000000'
unchanged
run 4 3 4 / 0 0
expect '최솟값은 5'
unchanged
run 2 1 1 101 1 n 2 0 0 0
expect '이전 메뉴로 돌아갑니다.'
unchanged
run 2 2 1 107 0 0 0
unchanged
run 3 1 1 101 0
grep -Fxq '========== 단일 수집 경로 ==========' output
expect '출발 R06C01 →'
grep -Eq '^R[0-9]+.*S' output
grep -Eq '^R[0-9]+.*@F' output
grep -Fq $'\033[36m' output
run 2 1? 0 0
expect '전체 수량이 현재 선반에'
unchanged
run 2 3 3 케이블 2 3 4 전자기기 2 3 5 3 1 1 101 3 1 2 999999 101 101 107 103 112 0 3 3 0
expect 'USB 케이블'
expect '중복 제외'
expect '미등록 또는 품절'
expect '최근접 순서'
expect '100회 반복'
expect '========== 검색 결과 =========='
expect '========== 성능 비교 =========='
unchanged
# Each mutation starts from exactly the same persisted sample.
undo_check() { run "$@" 5 4 y 5 3 0; expect '직전 상태 복원'; unchanged; }
undo_check 2 1 1 101 1 y
undo_check 2 1 2 101 3 102 5 0 y
run 2 1 2 101 3 102 5 0 n 0 0
expect '입고서 예상 경로'
expect '@ 내려놓는 위치'
unchanged
run 2 1 2 101 3 108 900000 0 108 0 102 5 0 e 101 4 0 y 0
expect '108 모니터 포함 전체 수량을 배치할 수 없습니다'
expect '입고서 일괄 입고 2종 9개'
run 2 3 1 101 2 3 1 102 5 3 0
expect '54개'
expect '85개'
expect '101(+4) 102(+5)'
cp baseline warehouse_save.txt
run 2 1 2 116 2 y 901 3 '새 상품' 분류 10 10 10 1 y n 4 0 y 0
expect '입고서 일괄 입고 2종 5개'
run 1 116 901 0 0
expect '116 휴지 [생활용품] 2개'
expect '901 새 상품 [분류] 3개'
cp baseline warehouse_save.txt
undo_check 2 2 1 107 5 y
undo_check 2 2 2 102 3 108 2 0 y
run 2 2 2 0 0 0
expect '주문서가 비어 있습니다'
unchanged
run 2 2 2 102 3 108 2 0 n 0 0
expect '주문서 출고 미리보기'
unchanged
run 2 2 2 102 3 /
unchanged
run 2 2 2 999999 102 3 102 4 108 3 2 0 y 0
expect '미등록 또는 품절'
expect '최댓값은 2'
expect '재고 80 → 76개'
expect '재고 2 → 0개'
expect '주문서 일괄 출고 2종 6개'
run 2 3 1 102 2 3 1 108 5 3 0
expect '성공 요청 1 출고량 4'
expect '성공 요청 1 출고량 2'
expect '102(-4) 108(-2)'
# Fail on the second line after staging the first, then inspect the live session.
awk '/^108 "/ {$(NF-2)="1000000000"; $(NF-1)="1000000000"} {print}' baseline > warehouse_save.txt
cp warehouse_save.txt capped
run 2 2 2 102 3 108 1 0 y 2 3 1 102 5 4 0
expect '출고 이력 상한'
expect '성공 요청 0 출고량 0'
expect '취소할 작업 없음'
cmp capped warehouse_save.txt
cp baseline warehouse_save.txt
undo_check 3 2 1 y
undo_check 3 2 2 y
undo_check 4 3 11 12 y y
undo_check 4 4 1 5 5 y y
undo_check 4 4 2 5 5 y y
undo_check 4 4 3 7 7 y y 116 '' y n y
undo_check 4 4 4 y
undo_check 3 4 100 42 1 y
expect '주문 생성 번호'
undo_check 4 2 2 2 100 60 50 100 y
undo_check 4 1 7 1 y
undo_check 2 5 y 0
undo_check 4 5
undo_check 2 4 116 '' y n
run 3 2 1 n 3 2 2 n 4 3 5 5 y 3 4 100 42 1 n 5 2 n 5 4 0
expect '활성 종류가 슬롯 수 초과'
expect '취소할 작업 없음'
unchanged
run 2 2 1 107 5 y 2 1 1 107 3 y 2 3 1 107 5 3 0
expect '성공 요청 1 출고량 5'
expect '출고 107'
run 2 3 1 107 5 4 0
expect '저장본 자동 복원'
expect '성공 요청 1 출고량 5'
expect '취소할 작업 없음'
cp baseline warehouse_save.txt
# Find an occupied shelf from a saved product record (last column is its grid cell).
cell=$(awk '/^101 "/ {print $NF}' baseline)
run 4 2 "$((cell / 10 + 1))" "$((cell % 10 + 1))" 0.1 0.1 0.1 0.001 0
expect '기존 재고 수용 불가'
unchanged
run 4 5 5 2 y 5 4 0
expect '불러오기 완료'
expect '취소할 작업 없음'
cp baseline warehouse_save.txt
run 4 3 9 10 y y 0
expect '크기 변경 9×10'
run 2 3 1 107 0
expect '노트북'
cp baseline warehouse_save.txt
run 4 1 5 4 y 4 1 4 5 0
expect '접근 통로 차단'
expect '장애물 설치 R05C04'
run 4 1 5 4 y 0
expect '장애물 제거 R05C04'
cp baseline warehouse_save.txt
run 4 4 1 5 5 y y 2 1 1 101 '다른 이름' 분류 1 10 10 10 1 y y 10 y 2 4 101 0
expect '카탈로그 ID가 기존 상품과 충돌'
run 2 3 2 '다른 이름' 0
expect '다른 이름'
cp baseline warehouse_save.txt
mkdir warehouse_save.txt.writing
printf 'interrupted\n' > warehouse_save.txt.writing/state
run 4 5 5 4 y 0
expect '직전 상태 복원'
unchanged
grep -Fxq interrupted warehouse_save.txt.writing/state
rm warehouse_save.txt.writing/state
rmdir warehouse_save.txt.writing
# A failed atomic replacement must retain the destination and keep the session unsaved.
mv warehouse_save.txt previous
mkdir warehouse_save.txt
cp baseline warehouse_save.txt/original
run 5 1 y 0 2
expect '저장 실패'
expect '[미저장]'
cmp baseline warehouse_save.txt/original
rm warehouse_save.txt/original
rmdir warehouse_save.txt
mv previous warehouse_save.txt
run 4 6 2 5 y 5 4 2 2 2 45 60 50 100 5 4 0
expect '이미 적용되어'
expect '현재 부족 기준과 같습니다'
expect '현재 선반 규격과 같습니다'
expect '취소할 작업 없음'
unchanged
run 3 2 1 n 0
test "$(grep -c '적재 방향' output)" -le 2
expect '재배치 적용'
unchanged
printf '%s\n' WAREHOUSE_V2 > warehouse_save.txt
run 4 5 0 2
expect '저장본 보호'
grep -Fxq WAREHOUSE_V2 warehouse_save.txt
run 4 5 5 1 n 0 1 y
expect '저장 완료'
run bad 2 1 / 1 1 123
expect '입력 종료'
# The stocked V3 shelf at cell 8 becomes an aisle in the 5x5 block layout.
{
    echo WAREHOUSE_V3
    echo '5 5 5 0 1000 600 500 100000'
    echo 6
    for cell in 6 7 8 11 12 13; do echo "$cell 1000 600 500 100000"; done
    echo 0
    echo 1
    echo '801 "기존 상품" "분류" 100 100 100 100 1 1 2 1 1 3 8'
    echo 1
    echo '1 "기존 작업"'
    echo END
} > warehouse_save.txt
cp warehouse_save.txt legacy
run 1 801 0 0 2
expect '2×2 선반으로 전환'
expect '전체/사용/빈 슬롯 4/1/3'
cmp legacy warehouse_save.txt
run 5 1 y 0
grep -Fxq WAREHOUSE_V4 warehouse_save.txt
run 1 801 0 5 3 0
expect '전체/사용/빈 슬롯 4/1/3'
expect '성공 요청 1 출고량 3'
expect '기존 작업'
echo 'PASS: 콘솔 조회·변경·취소·Undo·자동 저장·복구·실패·EOF'
# end
