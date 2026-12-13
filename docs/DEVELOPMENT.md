# 스프라이트 편집과 릴리스 제작

## 편집할 파일 고르기

`assets/sprites`에는 네 작품에서 캐릭터용으로 추가한 **71개 시트**가 있습니다. 게임에 적용하는 색인 GIF입니다. 색은 게임이 적용하는 팔레트에 따라 달라질 수 있으므로 편집할 때 투명 인덱스와 기존 셀의 위치를 유지하세요. 오브젝트·배경과 캐릭터가 섞인 원작 시트는 구매한 설치에서 패치를 적용해 꺼내 볼 수 있습니다. [에셋별 SHA-256](../assets/index.json)

`assets/characters`에는 레터박스용 네 인물 원화, 히나의 두 의상과 해둥이의 작은 도트, 유니의 꼬리와 후야의 대기 프레임을 넣었습니다. 예를 들어 해둥이 원화의 두 자세를 수정한 다음 아래 명령을 실행하면 기본 크기와 8배 미리보기를 다시 만듭니다. [편집 원화](../assets/characters/haedoong)

```powershell
py -3 -m pip install Pillow numpy
py -3 .\development\art\haedoong.py
```

## 코드와 재현 범위

- `development/formats`는 색인 GIF와 RSDK 애니메이션의 시트·프레임·기준점을 읽고 쓰는 제작 코드입니다.
- `development/render`는 작품별 렌더링 어댑터의 개발 소스입니다. 레거시 공용 렌더러, 소닉 3 & 너클즈의 팔레트 및 동작 처리, CD의 구출 동물 연결을 살펴볼 수 있습니다. 일부는 개발 단계의 스냅숏입니다. 전체 네이티브 DLL 재컴파일에는 별도의 SDK와 당시 생성 헤더·표가 필요합니다. 릴리스용 패처는 프로젝트에서 검증한 DLL을 복원합니다.
- `tools/build_release.py`의 입력은 정품 설치, RSDKv5UExtract, 로컬의 완성된 작품별 편집 폴더입니다. 공용 메뉴와 가이드의 같은 변경 데이터는 한 번만 저장하며 각 모드의 경로로 복원합니다.
- `tools/patch_format.py`는 표준 BSDIFF40의 단일 제어 레코드를 사용합니다. 일치하는 입력 바이트와 출력 바이트의 차이를 기록하고, 입력보다 긴 출력은 끝에 추가합니다. 새 프로젝트 파일은 별도 항목에 담습니다. 복원 전에 원본 SHA-256, 복원 후에 결과의 크기와 SHA-256을 확인합니다.
- `development/gamegear`에는 복원된 카트리지를 적용하고 되돌리는 스크립트가 있습니다. 정품 카트리지 컨테이너에 직접 차이를 적용하므로 플레이어가 ROM을 구할 필요가 없습니다.

## 유니 비행 프레임 · v390

비행은 플레이어의 표시 기준점에서 눈과 이마 뿔의 좌표를 비교합니다. 강지 1·2·3의 일반 비행은 네 자세, CD는 두 자세입니다. 눈의 가로 좌표는 +3, 높이는 −13 또는 −14이며, 뿔 끝은 같은 눈보다 한 칸 앞, 아홉 칸 위입니다. 날개 폭에 따라 달라지는 그림의 왼쪽 끝을 기준으로 삼으면 첫 자세에서 얼굴이 바깥으로 튑니다.

- [표시 위치 비교](yuni-flight-v390.gif)에서 왼쪽은 v389, 오른쪽은 v390입니다. 네 자세를 실제보다 천천히 반복합니다.
- CD는 [YuniIdle.gif](../assets/sprites/CD/YuniIdle.gif)의 아래쪽에 일반 비행과 지친 비행을 두 장씩 추가했습니다. Tails.ani의 두 동작만 이 칸을 가리킵니다.
- 강지 1·2의 변신 비행은 두 번째 기본 프레임에서 같은 자세가 왼쪽으로 2칸, 아래로 6칸 밀렸습니다. 두 프레임에서 날갯짓 4단계와 밝기 4단계의 최종 표시 기준점을 통일했습니다.
- [작품별 프레임 좌표](../development/formats/yuni_flight_v390.json)는 시트 안의 위치와 게임 안의 표시 기준점을 함께 기록합니다. [설치 검증](../verification-steam-v1.0.0.json)의 yuni_flight_sha256 항목으로 v390에서 바뀐 파일 9개의 내용을 확인할 수 있습니다.

## 강지 3 & 에버리스의 정산 불꽃 · v391

[네 캐릭터의 불꽃 비교](result-flames-v391.png) · [색상과 주인공 판별](../development/render/s3k/result_flames_v391.h) · [그리기 처리](../development/render/s3k/draw_result_flames_v391.inl)

일반 정산은 BONUS와 TOTAL을, 블루 스피어는 SCORE, RING BONUS, PERFECT, CONTINUE, COIN BONUS를 처리합니다. 일반 정산은 1P를 따릅니다. 블루 스피어는 처음 그린 주자를 기억하고, 에메랄드 결과에 이름이 나오면 해당 캐릭터를 우선합니다. 유니가 동행하거나 캐릭터 이름이 없는 정산에서도 주인공의 색을 유지합니다.

불꽃이 들어간 칸을 그릴 때만 팔레트 세 색을 바꾼 뒤 원래 값으로 복원합니다. 가운데 흰 점과 글자색은 그대로입니다. 네 캐릭터와 일곱 항목의 조합을 렌더링 검사로 확인했습니다. 실제 Steam 한국어판에서는 머시룸 힐 1막의 히나와 블루 스피어의 히나 단독 및 강지·유니 동행 정산을 확인했습니다.

## 일반 유니의 눈과 표정 · v392

[변경 전후 비교](yuni-face-v392.png) · [작품별 시트와 좌표](../development/formats/yuni_face_v392.json)

네 작품의 스프라이트 시트 10개에서 일반 유니의 얼굴 112장을 고쳤습니다. 같은 칸을 여러 동작이 참조하면 한 번만 셌습니다. 강지 1과 2는 각각 26장, CD는 22장, 3 & 에버리스는 컨티뉴와 스노보드 자세를 포함해 38장입니다. 대기·걷기·달리기는 v388의 눈과 앞머리 음영을 복원했고, 비행과 동료를 들어 올리는 자세는 v390에서 잡은 머리 위치에 맞췄습니다.

투명 영역과 팔레트, 애니메이션 기준점은 유지했습니다. 한국어 Steam판 강지 CD 팜트리 패닉 1막에서 대기·걷기·비행이 보이는 50장의 캐릭터 도트를 대조했습니다. 다른 세 작품은 파일을 검사했습니다. 시트별 SHA-256은 [설치 검증 결과](../verification-steam-v1.0.0.json)의 yuni_face_sha256 항목에 있습니다.

## Steam 배포 ZIP 빌드와 검사 · v392

이 절차는 설치기를 다시 만드는 개발자용입니다. 일반 설치에는 [Steam 배포 ZIP](INSTALL.md) 한 개면 됩니다.

릴리스에서 압축을 푼 patches.zip을 입력으로 사용합니다. Windows x64의 CPython 3.12에서 저장소 루트 기준으로 실행하세요.

```powershell
py -3.12 -m pip install PyInstaller==6.17.0
py -3.12 tools/build_player_setup.py --steam-patch "D:\Build\v392\patches.zip" --output dist
py -3.12 tools/verify_steam_bundle.py --bundle "dist\GangziOrigins_Steam_v1.0.0_GitHub.zip" --retail "D:\SteamLibrary\steamapps\common\SonicOrigins" --report "D:\Build\steam-verify.json"
```

빌드 시 패치와 로더의 SHA-256을 검사합니다. 검증기는 정품에서 필요한 파일을 임시 폴더로 복사하고, 외부 Python을 실행 경로에서 제외한 상태로 오프라인 설치·검사·중복 설치·복원을 확인합니다. 이전 공개 ZIP도 있으면 검증 명령에 `--previous-bundle`과 v391 ZIP의 경로를 추가해 이전 판 덮어쓰기 방지와 복원도 확인할 수 있습니다. [검증 기록](../verification-steam-v1.0.0.json)

현재 패치의 제작에 사용한 원본 편집 폴더 전체는 이 저장소에 포함되지 않습니다. 아래 절차는 초기 1.0.0 및 이전 형식의 제작 기록입니다.

## 이전 Steam 패치 제작 기록

Windows x64의 CPython 3.12에서 저장소 루트를 기준으로 실행합니다. 기존 1.0.0 패치, 지원하는 Steam 설치, 같은 판의 작품별 편집본이 필요합니다. 첫 명령은 제작용 환경에만 적용합니다.

```powershell
py -3.12 -m pip install PyInstaller==6.17.0
py -3.12 tools/build_steam_patch.py --old-patch "D:\Build\Gangzi-Origins-v1.0.0.gopatch" --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --edits "D:\GangziEdits\v385" --output "D:\Build\patches.zip"
```

빌드 도구는 기존 배포본의 해시와 편집본의 출력 해시를 확인합니다. 네 작품의 아카이브 입력은 정품 파일에 저장된 바이트 구간을 기준으로 차이를 다시 계산합니다. `patches.zip`에는 구간의 위치·길이·해시와 차이 데이터가 들어가며, 플레이어 쪽에서는 필요한 구간을 직접 읽습니다. 네 작품 외부의 공용 메뉴와 게임기어는 기존 차이 데이터를 재사용합니다.

이전 단일 EXE 제작 명령은 `tools/build_player_setup.py --output dist`입니다. [이전 설치기 검증 기록](../verification-setup-v1.0.0.json)

## 로컬 편집본에서 패치 다시 만들기

원본 자료가 있는 Windows PC에서 저장소 루트를 기준으로 실행합니다. `--edits`는 `Origins/GangZi&Everys_Origins_*_Preview`와 `GameGear/GameGear_KO_Local`을 담은 로컬 편집 폴더입니다. 네 작품의 모드 이름과 버전은 저장소의 [배포용 mod.ini](../development/mods)에서 읽습니다. 출력 파일에는 사용하지 않은 새 이름을 지정하세요.

```powershell
py -3 .\tools\build_release.py --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --edits "D:\GangziEdits\v385" --extractor "D:\Tools\RSDKv5Extract\RSDKv5Extract.exe" --output "D:\Build\Gangzi-Origins-v1.0.0.gopatch"
py -3 .\tools\verify_release.py --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --edits "D:\GangziEdits\v385" --extractor "D:\Tools\RSDKv5Extract\RSDKv5Extract.exe" --patch "D:\Build\Gangzi-Origins-v1.0.0.gopatch" --report "D:\Build\verification.json"
```

검증기는 정품 데이터로 임시 폴더에 복원한 뒤 실제 편집본에서 별도로 구한 파일 목록과 바이트를 대조합니다. 게임기어는 시험용 설치 사본에서 변경된 13개와 원본 유지 1개를 확인하고 복원합니다. 다른 입력을 넣으면 완성 폴더를 만들기 전에 멈추는 경우도 시험합니다. [1.0.0 검증 기록](../verification-v1.0.0.json)

검증 결과를 저장소의 `verification-v1.0.0.json`에 반영한 뒤 `tools/package_windows.py --patch <패치 파일> --output <릴리스 폴더>`를 Python으로 실행하면 Windows ZIP과 `SHA256SUMS.txt`가 생성됩니다. 선택 설정도 지정 리비전으로 다시 생성해 소닉 1의 290개, 소닉 2의 470개 파일을 한복 편집본과 대조했습니다.

캐릭터 소개의 네 스프라이트는 원본 크기의 게임 프레임을 같은 배율로 확대한 PNG입니다. 각 파일의 출처 시트, 애니메이션 이름, 프레임 번호와 좌표는 [에셋 목록](../assets/index.json)에 있습니다.
