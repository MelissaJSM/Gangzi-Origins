# Gangzi Origins (Sonic Origins Fan Mode)

**강지 오리진스**는 Windows용 **Sonic Origins Plus**를 강지·유니·후야·히나로 플레이하는 한국어 비공식·비영리 팬 모드입니다. Steam 정품 설치에서 본편 네 작품과 게임기어 컬렉션을 사용합니다.

> [!IMPORTANT]
> **이 프로젝트는 제작 과정에서 생성형 AI의 도움을 받았습니다.** OpenAI Codex를 코드 작성·패치 제작·테스트에 사용했고, 일부 캐릭터 원화와 스프라이트 초안에는 OpenAI 이미지 생성을 사용했습니다. 캐릭터 배역, 의상, 동작과 수정 방향은 제작자가 정했습니다.

## 캐릭터 소개

| 강지 | 아야츠노 유니 | 사키하네 후야 | 시라유키 히나 |
| :---: | :---: | :---: | :---: |
| ![단발에 트랙 재킷을 입은 강지](assets/characters/gangzi/portrait-poses.png) | ![날개를 편 유니](assets/characters/yuni/portrait-poses.png) | ![뿔과 날개가 보이는 후야](assets/characters/huya/portrait-poses.png) | ![뿅망치를 들어 올린 히나](assets/characters/hina/portrait-poses.png) |
| ![달리는 강지의 게임 스프라이트](assets/characters/gangzi/run.png) | ![날개를 펴고 비행하는 유니의 게임 스프라이트](assets/characters/yuni/flight.png) | ![앞으로 활공하는 후야의 게임 스프라이트](assets/characters/huya/glide.png) | ![평상복 차림으로 뿅망치를 든 히나의 게임 스프라이트](assets/characters/hina/hammer.png) |
| 소닉의 달리기와 스핀을 이어받습니다. | 테일즈의 비행과 동행을 맡습니다. | 너클즈의 활공과 벽타기를 맡습니다. | 에이미의 뿅망치를 쓰며 평상복에서 한복으로 변신합니다. |

각 원화 아래에 게임에서 쓰는 대표 동작 한 프레임을 같은 배율로 실었습니다. 강지·유니·히나는 소닉 2, 후야는 소닉 3 & 너클즈에서 가져왔습니다. [작품별 스프라이트 시트](assets/sprites) · [캐릭터 원화](assets/characters)

## 다운로드와 시작

**1.0.0**은 Windows Steam판용 한국어 패치입니다. 아래 ZIP을 받아 압축을 푸세요. **Code → Download ZIP**에는 편집용 그림과 제작 코드가 들어 있습니다. [Windows 패치 다운로드](https://github.com/MelissaJSM/Gangzi-Origins/releases/download/v1.0.0/Gangzi-Origins-v1.0.0-Windows.zip) · [1.0.0 릴리스](https://github.com/MelissaJSM/Gangzi-Origins/releases/tag/v1.0.0)

1. Steam에서 Sonic Origins와 Plus 확장팩을 설치하고 게임 언어를 한국어로 설정합니다. Windows용 Python 3.11 이상과 RSDKv5UExtract v1.4를 준비합니다.
2. 릴리스 ZIP을 풀고 `Apply.cmd`를 실행합니다. 차례로 Steam의 `SonicOrigins` 폴더, `RSDKv5Extract.exe`, 결과를 받을 위치를 선택합니다.
3. 생성된 `Gangzi-Origins-v1.0.0/Origins` 안의 작품별 모드 폴더를 Hedge Mod Manager의 Sonic Origins 모드 폴더에 넣고 원하는 작품을 켭니다. 게임기어는 생성된 `GameGear/Apply.cmd`로 적용합니다.

게임기어만 설치하는 명령, 히나 한복의 추가 설정, 이전 판에서 갱신하는 방법과 복원 절차를 설치 안내에 담았습니다. [설치·복원](docs/INSTALL.md) · [Steam 원작](https://store.steampowered.com/app/1794960/Sonic_Origins/) · [Plus 확장팩](https://store.steampowered.com/app/2343200/)

## 작품별 변경점

| 작품 | 플레이에서 볼 수 있는 변경 |
| --- | --- |
| 소닉 1 · **GANGZI** | 그린 힐과 회전 미로의 플레이어, 1UP 얼굴, 정산 이름과 엔딩 자세를 교체했습니다. |
| 소닉 CD · **GANGZI CD** | 강지가 만나는 히나, 메탈강지의 납치와 경주, 구출 장면, 축소 광선을 맞았을 때의 작은 플레이 도트를 작업했습니다. |
| 소닉 2 · **GANGZI 2** | 에메랄드 힐의 동행, 하프파이프 뒷모습, 비행기 조종석, 데스 에그의 메카강지 1호기와 엔딩을 작업했습니다. |
| 소닉 3 & 너클즈 · **GANZI 3 & EVERYS** | 후야의 활공과 벽타기, 히든 팰리스 벽화, 메카강지 2호기, 일반·변신 엔딩을 작업했습니다. |
| 게임기어 | 12개 선택 항목 가운데 11작품의 타이틀·선택창·주행 또는 플레이 도트를 작품별로 교체했습니다. 민빈 머신은 원작판으로 열립니다. 지역판을 포함해 패치 대상 파일은 13개입니다. |

한국어 섬 메뉴, ‘맵 열기’, 가이드·매뉴얼, 레터박스, 뮤지엄 입구와 사운드 표지에도 교체 그림이 나옵니다. 타이틀 섬에서 움직이는 **3D 모델은 원작 모습**을 사용합니다.

## 소스와 제작 자료

| 위치 | 내용 |
| --- | --- |
| [캐릭터 원화와 도트](assets/characters) | 네 주인공의 원화와 대표 동작, 히나의 평상복·한복, 메탈강지와 메카강지의 작업본 |
| [작품별 스프라이트 시트](assets/sprites) | 게임에 사용한 캐릭터 전용 GIF 시트. 색인 팔레트와 좌표를 보존했습니다. |
| [그림·애니메이션 제작 코드](development) | 도트 변환, 애니메이션 포맷, 렌더링 코드와 게임기어 설치·복원 소스 |
| [패치 도구](tools) | 차이 파일 생성·적용·검증과 소닉 1·2 히나 한복 설정 |
| [패치 검증 결과](verification-v1.0.0.json) | 작품별 파일 수, 입력·출력 SHA-256, 게임기어 설치·복원 결과 |

버그 제보에는 릴리스 버전, 작품·모드, 캐릭터, 스테이지와 재현 동작을 적어주세요. [제작 및 검증 범위](docs/DEVELOPMENT.md) · [문제 제보](https://github.com/MelissaJSM/Gangzi-Origins/issues)

## 저작권과 크레딧

Sonic Origins와 소닉 캐릭터·음악·로고·게임 자료의 권리는 SEGA 및 해당 권리자에게 있습니다. 강지·유니·후야·히나와 관련 명칭, 캐릭터 디자인, 참고 일러스트의 권리는 스텔라이브 및 각 권리자에게 있습니다. 이 프로젝트는 팬이 제작하며 무료로 제공합니다.

프로젝트 코드, 팬아트와 외부 라이브러리의 이용 조건은 각각 다릅니다. 권리자가 수정 또는 삭제를 요청할 수 있는 경로와 AI 사용 내역을 함께 안내합니다. [권리·AI 사용 안내](NOTICE.md) · [이용 조건](LICENSE.md) · [제3자 고지](third_party/README.md)
