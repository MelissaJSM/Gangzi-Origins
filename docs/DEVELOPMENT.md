# 스프라이트 편집과 릴리스 제작

## 편집할 파일 고르기

`assets/sprites`에는 네 작품에서 캐릭터용으로 추가한 **70개 시트**가 있습니다. 게임에 적용하는 색인 GIF입니다. 색은 게임이 적용하는 팔레트에 따라 달라질 수 있으므로 편집할 때 투명 인덱스와 기존 셀의 위치를 유지하세요. 오브젝트·배경과 캐릭터가 섞인 원작 시트는 구매한 설치에서 패치를 적용해 꺼내 볼 수 있습니다. [에셋별 SHA-256](../assets/index.json)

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

## Windows 간편 설치기 빌드

Windows x64의 CPython 3.12에서 저장소 루트를 열어 실행합니다. 빌드 도구는 고정한 배포본에서 HiteModLoader를 가져와 아카이브와 DLL의 SHA-256을 각각 확인합니다. 설치기 출력은 `dist/Gangzi-Origins-v1.0.0-Setup.exe`입니다.

```powershell
py -3.12 -m pip install PyInstaller==6.17.0
py -3.12 tools/build_player_setup.py --output dist
```

`player_game.py`는 Steam 라이브러리와 모드 관리자 프로필을 찾고, `player_install.py`는 패치 준비와 설치 전 백업·복원을 담당합니다. 배포용 EXE는 GUI와 같은 코드로 `--install --game <게임 폴더>`와 `--restore --game <게임 폴더>`를 실행할 수 있습니다. 이때 진행 기록은 `%LOCALAPPDATA%/GangziOrigins/last-install.log`에 남습니다. 설치 검증에는 정품 파일을 복사한 별도 게임 폴더를 사용하세요.

배포용 EXE로 별도 Steam 사본에 온라인 설치 후 오프라인 복원을 실행하고 파일별 해시를 대조했습니다. 기존 로더와 모드가 있는 프로필에서는 오프라인 설치, 외부 변경 감지, 중단된 복원의 재개도 확인했습니다. [간편 설치기 검증 기록](../verification-setup-v1.0.0.json)

## 로컬 편집본에서 패치 다시 만들기

원본 자료가 있는 Windows PC에서 저장소 루트를 기준으로 실행합니다. `--edits`는 `Origins/GangZi&Everys_Origins_*_Preview`와 `GameGear/GameGear_KO_Local`을 담은 로컬 편집 폴더입니다. 네 작품의 모드 이름과 버전은 저장소의 [배포용 mod.ini](../development/mods)에서 읽습니다. 출력 파일에는 사용하지 않은 새 이름을 지정하세요.

```powershell
py -3 .\tools\build_release.py --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --edits "D:\GangziEdits\v385" --extractor "D:\Tools\RSDKv5Extract\RSDKv5Extract.exe" --output "D:\Build\Gangzi-Origins-v1.0.0.gopatch"
py -3 .\tools\verify_release.py --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --edits "D:\GangziEdits\v385" --extractor "D:\Tools\RSDKv5Extract\RSDKv5Extract.exe" --patch "D:\Build\Gangzi-Origins-v1.0.0.gopatch" --report "D:\Build\verification.json"
```

검증기는 정품 데이터로 임시 폴더에 복원한 뒤 실제 편집본에서 별도로 구한 파일 목록과 바이트를 대조합니다. 게임기어는 시험용 설치 사본에서 변경된 13개와 원본 유지 1개를 확인하고 복원합니다. 다른 입력을 넣으면 완성 폴더를 만들기 전에 멈추는 경우도 시험합니다. [1.0.0 검증 기록](../verification-v1.0.0.json)

검증 결과를 저장소의 `verification-v1.0.0.json`에 반영한 뒤 `tools/package_windows.py --patch <패치 파일> --output <릴리스 폴더>`를 Python으로 실행하면 Windows ZIP과 `SHA256SUMS.txt`가 생성됩니다. 선택 설정도 지정 리비전으로 다시 생성해 소닉 1의 290개, 소닉 2의 470개 파일을 한복 편집본과 대조했습니다.

캐릭터 소개의 네 스프라이트는 원본 크기의 게임 프레임을 같은 배율로 확대한 PNG입니다. 각 파일의 출처 시트, 애니메이션 이름, 프레임 번호와 좌표는 [에셋 목록](../assets/index.json)에 있습니다.
