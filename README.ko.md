<p align="center"><a href="README.md">English</a> · <strong>한국어</strong></p>

<p align="center"><img src="packaging/logo/logo.svg" width="160" alt="바나나 갈기를 단 체스 나이트"></p>

<h1 align="center">BananaChess</h1>

<p align="center">
  <a href="https://github.com/ievy3/BananaChess/releases/latest"><img src="https://img.shields.io/github/v/release/ievy3/BananaChess?label=release&amp;labelColor=14553f&amp;color=facc3c" alt="최신 릴리스"></a>
  <a href="https://github.com/ievy3/BananaChess/releases"><img src="https://img.shields.io/github/downloads/ievy3/BananaChess/total?label=downloads&amp;labelColor=14553f&amp;color=facc3c" alt="GitHub 다운로드 수"></a>
  <a href="https://github.com/Bananalinux/BananaLinux"><img src="https://img.shields.io/badge/BananaOS-0.8.3-facc3c?labelColor=14553f" alt="BananaOS 0.8.3에서 시험"></a>
  <a href="#시험한-기기"><img src="https://img.shields.io/badge/for-RG%20DS%20%C2%B7%20RG%20DS%20Plus-facc3c?labelColor=14553f" alt="RG DS와 RG DS Plus용"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/license-GPL--3.0--or--later-facc3c?labelColor=14553f" alt="라이선스: GPL 3.0 또는 그 이후 버전"></a>
</p>

<p align="center"><strong>RG DS와 RG DS Plus에서 체스를 두고 보세요.</strong><br>BananaOS용 비공식 <a href="https://lichess.org">Lichess</a> 앱입니다. 위 화면에는 시계와 수순이, 아래 화면에는 손으로 두는 판이 나옵니다.</p>

<p align="center"><a href="https://github.com/ievy3/BananaChess/releases/latest"><strong>다운로드</strong></a> · <a href="#설치">설치</a> · <a href="#버튼">버튼</a> · <a href="docs/build.md">빌드</a> · <a href="docs/design.md">설계</a></p>

<p align="center">
  <a href="docs/img/game.png"><img src="docs/img/game.png" width="48%" alt="대국: 위 화면에는 시계와 수순, 아래 화면에는 판"></a>
  <a href="docs/img/home.png"><img src="docs/img/home.png" width="48%" alt="홈 화면"></a>
</p>

<p align="center"><sub>왼쪽은 대국, 오른쪽은 홈 화면입니다. 그림 속 사람과 대국은 지어낸 것입니다.</sub></p>

<details><summary>퍼즐, AI 대국, 라이트 테마</summary>

<p align="center">
  <a href="docs/img/puzzles.png"><img src="docs/img/puzzles.png" width="48%" alt="퍼즐의 난이도와 종류 고르기"></a>
  <a href="docs/img/puzzle.png"><img src="docs/img/puzzle.png" width="48%" alt="퍼즐: 백의 가장 좋은 수 찾기"></a>
</p>

<p align="center">
  <a href="docs/img/ai.png"><img src="docs/img/ai.png" width="48%" alt="AI 대국 만들기"></a>
  <a href="docs/img/light.png"><img src="docs/img/light.png" width="48%" alt="라이트 테마의 대국"></a>
</p>
</details>

## 기능

- **빠른 대국:** Lichess에서 다른 사람과 둡니다. 10+0, 10+5, 15+10, 30+0이 있고 캐주얼과 레이팅 중에 고릅니다.
- **AI 대국:** Lichess의 컴퓨터와 1~8단계로 둡니다. 시계는 있어도 되고 없어도 됩니다.
- **Lichess 퍼즐:** 오늘의 퍼즐을 풀거나, 종류와 난이도를 골라 이어서 풉니다. 힌트도 있습니다. 계정이 없어도 됩니다.
- **퍼즐 레이팅:** 로그인하면 웹사이트에서 풀 때처럼 Lichess의 내 퍼즐 레이팅에 반영됩니다. 연습할 때는 스위치로 끌 수 있습니다.
- **둘이서:** 한 기기에서 번갈아 둡니다. 네트워크도 계정도 필요 없고, 앱을 꺼도 두던 판이 남습니다.
- **Lichess TV:** 지금 열리는 최고의 대국을 봅니다. 계정이 없어도 됩니다.
- **말 옮기기:** 탭하기, 끌기, 십자키 중 편한 대로 쓰면 됩니다.
- **휴대폰으로 로그인:** QR 코드를 찍고 lichess.org에서 허용하면 됩니다. 기기에는 비밀번호를 입력하지 않습니다.
- **10개 언어:** 영어, 독일어, 스페인어, 핀란드어, 이탈리아어, 브라질 포르투갈어, 러시아어, 중국어 간체와 번체, 한국어입니다. 기기에 설정된 언어로 시작하고, 앱 설정에서 바꿀 수 있습니다. 한국어와 영어 말고는 원어민이 살펴보지 않았습니다.
- **판과 말 고르기:** 판 색 여섯 가지와 말 네 벌이 있습니다.
- **라이트·다크 테마**, 효과음, 앱 안에서 하는 업데이트가 있습니다.

## 설치

BananaOS와 카드의 빈 공간 약 40MB가 필요합니다. "둘이서"를 빼면 Wi-Fi도 필요합니다. 두 기기 모두 같은 파일을 받으면 됩니다.

1. [최신 릴리스](https://github.com/ievy3/BananaChess/releases/latest)에서 `BananaChess-<버전>-aarch64.zip`을 받아 압축을 풉니다.
2. `BananaChess.sh`, `BananaChess` 폴더, `media` 폴더를 SD 카드의 `roms/ports/`에 복사합니다. BananaOS의 파일 공유(**Settings > Network**)를 켜고 Wi-Fi로 복사하거나, 카드 리더를 씁니다. `media` 폴더가 이미 있으면 그대로 두고, `media/box/BananaChess.png`만 그 안의 `box` 폴더에 넣으세요.
3. 기기의 **Ports** 목록에서 **BananaChess**를 엽니다. 보이지 않으면 기기를 다시 시작하세요.

지우려면 복사한 것을 지우고, 설정과 로그인 정보가 든 `home/.config/bananachess`도 지웁니다.

## 버튼

| 버튼 | 대국 중 |
|---|---|
| 십자키, A | 말과 칸 고르기 |
| B | 고른 말 놓기, 지금 수로 돌아가기 |
| L / R | 지난 수 보기 |
| X | 판 뒤집기 |
| Y | 무르기나 무승부 제안(할 수 있을 때). 퍼즐에서는 힌트 |
| Start | 메뉴 |
| Select | 큰 시계 |
| F + Start | 종료 |

아래 화면은 모두 터치로도 조작할 수 있습니다.

## 시험한 기기

두 기기 모두 **BananaOS 0.8.3**에서 확인했습니다.

- **RG DS:** 퍼즐 풀기. 로그인, AI나 다른 사람과의 대국 시작, TV 보기, 터치로 말 옮기기는 BananaOS 0.8.1에서 확인했습니다.
- **RG DS Plus:** 로그인, 퍼즐 풀기와 퍼즐 레이팅 반영, 앱 안에서 하는 업데이트.

기기에서 온라인 대국을 끝까지 두기, 오래 쓰기, 덮개를 닫아 정말 잠들었을 때는 아직 확인하지 못했습니다.

**문제가 생기면** [이슈](https://github.com/ievy3/BananaChess/issues)에 기기 이름과 BananaOS 버전을 적어 주세요. 카드의 `home/.config/bananachess`에 있는 `log.txt`, `launcher.txt`, `crash.log`를 함께 올려 주시면 도움이 됩니다. 같은 폴더의 **`account.conf`는 절대 올리지 마세요.** 로그인 정보가 들어 있습니다.

## 알아 두세요

- **시간은 계속 흐릅니다.** 기기를 재우거나 덮개를 닫아도 Lichess의 시계는 멈추지 않습니다.
- **사람과 두는 불릿과 블리츠는 없습니다.** Lichess가 이런 앱에는 느린 대국만 허용합니다.
- **로그인 정보는 카드에 암호화되지 않은 채 저장됩니다.** 카드를 남에게 주기 전에 앱에서 로그아웃하고 `home/.config/bananachess` 폴더를 지우세요. lichess.org의 환경 설정 > 보안에서도 앱의 접근을 끊을 수 있습니다.

- **퍼즐 레이팅은 이렇게 바뀝니다.** 한 번에 풀면 이긴 것으로, 처음 틀린 수를 두면 진 것으로 칩니다. 그 전에 힌트를 보면 반영하지 않습니다. Wi-Fi가 없으면 결과를 저장했다가 나중에 보냅니다.
- **0.7.0 전에 로그인했다면** 대국은 그대로 됩니다. 퍼즐 레이팅을 반영하려면 퍼즐 화면에서 한 번 더 로그인하세요.

## 라이선스와 크레딧

[Noctil Patchworks (@ievy3)](https://github.com/ievy3)가 만들었습니다. [GNU 일반 공중 사용 허가서(GPL)](LICENSE) 버전 3 또는 그 이후 버전을 따르는 자유 소프트웨어이며, 어떤 보증도 하지 않습니다. 로고, 아이콘, 효과음, 그리고 클럽·심플·바나나 말은 이 앱을 위해 코드로 만들었습니다.

| 쓴 것 | 만든 사람 | 쓰임 | 라이선스 |
|---|---|---|---|
| [chess-library](https://github.com/Disservin/chess-library) | disservin | 체스 규칙 | MIT |
| [cburnett](https://en.wikipedia.org/wiki/User:Cburnett) | Colin M.L. Burnett | 기본 말 그림 | GPL 2.0 이상 |
| [Twinana](https://github.com/ievy3/Twinana) | Noctil Patchworks | 앱의 바탕, 그리기, 업데이트 | GPL 3.0 이상 |
| [Banana Air](https://github.com/ievy3/Banana-Air) | Noctil Patchworks | 휴대폰 로그인 페이지 | MIT |
| [banana-os-app-dev-guide](https://github.com/tonywei92/banana-os-app-dev-guide) | tonywei92 | 버튼, 터치, 잠들기 | MIT |
| [QR Code generator](https://www.nayuki.io/page/qr-code-generator-library) | Project Nayuki | QR 코드 | MIT |
| [stb_image](https://github.com/nothings/stb) | Sean Barrett | 그림 읽기 | 퍼블릭 도메인 / MIT |
| [Noto Sans CJK](https://github.com/notofonts/noto-cjk) | Adobe, Google | 글꼴 | OFL 1.1 |
| [DejaVu Sans](https://dejavu-fonts.github.io) | DejaVu, Bitstream, Tavmjong Bah | 글꼴 | Bitstream Vera, Arev |

각각의 라이선스는 그대로 유지됩니다. [전체 목록(영어)](packaging/licenses/THIRD-PARTY.txt)

대국과 중계, 퍼즐은 [Lichess](https://lichess.org)의 공개 API로 이어집니다. BananaChess는 Lichess가 만들지 않았으며 Lichess와 관계가 없습니다.
