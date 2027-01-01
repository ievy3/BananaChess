# 빌드와 시험

WSL의 Ubuntu 24.04에서 해요. 컴파일러와 ARM 패키지 목록이 필요하고, 준비 방법은 Twinana의 [docs/build.md](https://github.com/ievy3/Twinana/blob/main/docs/build.md)와 같아요(FFmpeg 부분은 필요 없어요).

```bash
bash tools/setup-build.sh          # 처음 한 번. ~/.cache/banana-chess에만 받음
make -j8 && bash tools/wsl-run.sh  # PC 창 두 개. APP_PANEL=1024x768을 붙이면 Plus 크기
make -j8 test                      # 단위 시험과 네트워크 시험 (흉내 서버 사용)
python3 -I tests/reconnect.py      # 서버, 와이파이 주소, 잠들기 뒤에 저절로 돌아오는지
python3 -I tests/login.py          # 로그인부터 로그아웃까지. 시험이 휴대폰 역할을 함 (40초쯤)
python3 -I tests/online.py         # AI 대국 처음부터 끝까지, 끊김과 오류까지 (1분쯤). SHOTS=<폴더>면 그림도 저장
python3 -I tests/puzzle.py         # 퍼즐: 풀기, 이어 풀기, 힌트와 정답, 레이팅 반영, 거절, 와이파이 끊김 (40초쯤)
python3 -I tests/update.py         # 업데이트를 찾고 받고 다음에 켤 때 넣기까지 (흉내 GitHub, 20초쯤)
python3 -I tests/put_update.py <폴더>  # 업데이트를 넣다가 전원이 꺼지는 모든 때
bash tests/shots.sh pages <폴더>    # 두 해상도에서 화면마다 그림 저장. REAL=1이면 실제 Lichess
python3 -I tools/check-lang.py     # 번역이 빠짐없는지
bash tests/shots.sh local <폴더>    # 둘이서 대국. ends는 승진·기권·합의 무승부, claim은 50수 무승부, puzzle은 퍼즐, aim은 터치 확인
bash packaging/build-bundle.sh     # 기기용 묶음: dist/<앱>-<버전>-aarch64.zip
```

말 그림(`assets/pieces/60.png`, `96.png`)은 원본 SVG를 바꿨을 때만 Windows에서 `python tools/make-pieces.py`로 다시 만들어요. 앱 자체 말(클럽, 심플, 바나나)의 SVG는 `python tools/draw-pieces.py`가 그려요. 번역을 고치면 `python -X utf8 tools/make-fonts.py <NotoSansCJK-Bold.ttc>`로 굵은 글꼴도 다시 만들어요(`check-lang.py`가 빠진 글자를 알려 줘요). 아이콘은 `python tools/make-icons.py`, 로고는 `python tools/make-logo.py`예요.

프로젝트 링크를 붙여넣은 곳에 나오는 그림은 `python tools/make-social.py`로 만들어요(`packaging/social.png`, 로고와 `docs/img/game.png`로 그림). GitHub에는 저장소의 Settings → General → Social preview에서 손으로 올려야 해요.

앱 이름은 `packaging/names.sh` 한 곳에만 있어요. 저장소 주소(`REPOSITORY`)도 거기에 있어요.

## 릴리스

`VERSION`을 올리고 묶음을 만든 뒤, 그 커밋에 `v<버전>` 태그를 달고 `dist/BananaChess-<버전>-aarch64.zip`을 그 이름 그대로 붙여 GitHub 릴리스로 올려요. 앱은 사전 릴리스(pre-release)를 보지 않아요.

## PC에서 쓰는 키

방향키, Enter(A), Esc(B), x, y, q(L), e(R), s(Start), Tab(Select), f(F). 아래 창의 마우스가 손가락이에요. F를 누른 채 Start를 누르면 꺼져요.

## 기기에 넣기

1. 묶음 zip을 풀어 안의 `BananaChess` 폴더와 `BananaChess.sh`를 카드의 `roms/ports`에 넣어요.
2. BananaOS의 Ports 목록에서 BananaChess를 켜요.

Apps 메뉴에 넣으려면 `BananaChess` 폴더를 `store/apps/bananachess`로 넣고, 그 안의 `launch.sh`를 부르는 스크립트를 `store/tiles/BananaChess.sh`로 둬요.

기록은 카드의 `home/.config/bananachess/log.txt`에 남고, 바로 앞 실행의 것은 `log.prev.txt`예요. 켜지지 않으면 같은 폴더의 `launcher.txt`와 `crash.log`를 봐요.

## 기기에서 확인할 것 (0~6단계의 통과 기준)

RG DS와 RG DS Plus 양쪽에서 해요.

- [ ] 두 화면이 모두 나오고 위아래가 맞음. 글과 말 그림이 선명함
- [ ] 버튼과 손가락으로 홈, TV, 설정을 오감
- [ ] F + Start로 꺼지고 메뉴로 돌아감
- [ ] TV를 2시간 켜 둠. 기록의 `tv …: open`, `lost`, `the longest gap` 줄로 끊긴 횟수와 돌아온 시간을 봄
- [ ] TV를 보다가 와이파이를 껐다 켬. `wifi: the address is back`부터 다음 `open`까지 30초 안
- [ ] TV를 보다가 덮개를 닫았다 엶. 다시 이어짐
- [ ] 수가 놓일 때 두 화면이 끊겨 보이지 않음
- [ ] 설정 → Lichess 계정에서 안드로이드 크롬으로 로그인. 휴대폰 카메라가 QR을 읽고, Authorize 뒤 "기기를 확인하세요"가 나오고, 홈에 아이디가 보임
- [ ] 로그아웃한 뒤 아이폰 사파리로 똑같이
- [ ] 앱을 껐다 켜도 로그인이 남아 있음. 로그아웃하면 Lichess의 `account/security` 목록에서도 사라짐

- [x] 설정 → 터치 확인에서 폰을 100번 누름. RG DS에서 1번 빗나가 "수 확인"의 기본값을 끔으로 정함. 기록의 `aim:` 줄에 평균 어긋남도 남음
- [ ] 둘이서 대국을 한 판 둠: 탭, 끌기, 십자키, 승진, 무르기. 두는 도중 앱을 껐다 켜면 이어짐
- [x] 말을 끌 때 끊겨 보이지 않음. RG DS에서 확인
- [ ] AI 대국을 시계 없이 한 판, 5+3으로 한 판 끝까지 둠. 결과 화면과 QR이 맞음 (RG DS에서 시계 없는 대국이 시작되고 몇 수가 오간 것까지 확인)
- [ ] 대국 중 덮개를 닫았다 엶. 이어지고, 시계가 Lichess와 맞음 (RG DS: 잠들지 않는 설정에서 덮개를 닫아도 연결 유지. 충전 중 전원 버튼으로 11초 멈춤, 깨어난 뒤 10초 만에 복귀. 진짜 잠들기는 아직)
- [ ] 대국 중 메뉴로 나가거나 앱을 껐다 켠 뒤 홈의 "이어 두기"로 돌아감
- [ ] 무르기, 기권, 첫 수 전의 중단
- [ ] 시계 없는 AI 대국을 손대지 않고 30분 열어 둠. 기록의 `game: open`, `lost`, `the longest gap` 줄로 끊긴 횟수를 봄
- [ ] 빠른 대국 → 캐주얼로 상대를 찾아 3판 끝까지 둠. 상대를 찾으면 판이 저절로 나옴 (RG DS에서 진짜 상대와 이어져 판이 열린 것까지 확인. 끝까지 두는 것은 하지 않고 넘어가기로 함)
- [x] 찾다가 멈추고 바로 다시 찾기를 세 번. `429`가 없음 (기록의 `seek` 줄). RG DS에서 확인
- [ ] 대국 중 무승부를 제안하고, 상대의 제안에 답함
- [ ] 찾는 중에 덮개를 닫으면 찾기가 멈추고, 열면 그렇다고 나옴
- [ ] 새 모양이 두 화면에서 매끄러움. 기록 끝의 `drawing:` 줄에 한 번 그리는 데 걸린 시간이 남음
- [ ] 메뉴와 말의 소리가 알맞은 크기로 나고, 기기의 소리 설정과 설정 → 소리를 따름
- [x] 자동 업데이트: 낮은 버전에서 새 버전으로 넘어감. RG DS에서 0.6.0이 GitHub의 0.6.1로 바뀌고 파일 58개가 릴리스와 같음을 확인. RG DS Plus(BananaOS 0.8.3)에서 0.6.96이 GitHub의 0.7.0으로 바뀌고 파일 76개가 같음을 확인

브라우저가 돌아오기를 막으면 그 브라우저 이름과 화면에 나온 글을 적어 둬요. 그동안은 토큰 파일로 로그인해요: `lichess.org/account/oauth/token/create`에서 `board:play`, `puzzle:read`, `puzzle:write`만 켠 토큰을 만들어 카드의 `home/.config/bananachess/token.txt`에 저장하고 앱을 켜요. 로그인되면 앱이 그 파일을 지워요.
