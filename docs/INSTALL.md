# Windows에서 설치하고 복원하기

## 처음 설치하기

Windows 10·11 64비트용입니다. Steam판 **Sonic Origins와 Plus 확장팩**을 설치하고 Steam 게임 속성에서 언어를 **한국어**로 설정하세요. 확인한 Steam 빌드는 `12197262`입니다.

1. 게임과 실행 중인 모드 관리자를 닫은 뒤 **Gangzi-Origins-v1.0.0-Setup.exe**를 받습니다. [간편 설치기 다운로드](https://github.com/MelissaJSM/Gangzi-Origins/releases/download/v1.0.0/Gangzi-Origins-v1.0.0-Setup.exe)
2. 파일을 열어 **Steam 게임 폴더**를 확인하고 **설치**를 누릅니다. 빈칸이면 Steam 라이브러리에서 게임 우클릭 → **관리 → 로컬 파일 보기**를 열고, 설치기의 **폴더 선택**으로 같은 `SonicOrigins` 폴더를 지정하세요.
3. 설치기가 공식 배포처에서 약 380 MiB를 받아 확인한 뒤 본편 네 작품을 활성화하고 게임기어를 적용합니다. 완료 메시지가 뜨면 Steam에서 **플레이**를 누릅니다.

**되돌리기.** 게임을 닫고 같은 설치기에서 **설치 전 상태로 복원**을 누릅니다. 게임 폴더 안의 `GangziOrigins-Setup`에는 복원에 필요한 백업과 기록이 있습니다. 인터넷 연결이 끊겨도 복원할 수 있습니다. 도중에 재부팅되면 설치기를 다시 열어 복원한 다음 설치하세요.

**다른 모드를 사용 중일 때.** 호환되는 HiteModLoader 프로필에서는 기존 모드와 함께 등록합니다. 복원하면 설치 직전의 프로필과 카트리지로 돌아갑니다. 이후 프로필이나 모드 파일을 직접 수정했다면 바뀐 파일을 따로 보관하고 설치 당시 상태로 되돌린 후 복원하세요. 다른 로더를 쓰거나 모드 프로필을 게임 폴더 밖에 보관한다면 아래 수동 설치로 필요한 작품만 적용할 수 있습니다.

**오프라인 설치.** 다른 PC에서 수동판 ZIP과 원 제작자의 `RSDKv5Extract.7z`를 받아 설치기 옆에 두면 같은 **설치** 버튼을 사용할 수 있습니다. 설치기는 각 파일의 SHA-256을 확인합니다. Windows 기본 압축 도구를 사용할 수 없는 경우에는 7z를 미리 풀어 `RSDKv5Extract.exe`와 `RSDKv5.dll`을 설치기 옆에 놓으세요. [수동판 ZIP](https://github.com/MelissaJSM/Gangzi-Origins/releases/download/v1.0.0/Gangzi-Origins-v1.0.0-Windows.zip) · [원 제작자 읽기 도구](https://github.com/Axanery/RSDKv5UExtract/releases/tag/v1.4)

## 수동 설치 준비물

아래 절차는 작품을 개별로 고르거나 기존 모드 관리자로 직접 적용할 때 사용합니다.

- Windows용 Steam 정품 **Sonic Origins + Plus 확장팩**. 검증한 Steam 빌드 ID는 `12197262`이며 게임 버전은 `2.0.2.2667`입니다. Steam의 게임 속성에서 한국어를 선택합니다. [게임](https://store.steampowered.com/app/1794960/Sonic_Origins/) · [Plus 확장팩](https://store.steampowered.com/app/2343200/)
- **Python 3.11 이상**. 패치 적용에는 기본 라이브러리만 사용합니다. [Windows용 Python](https://www.python.org/downloads/windows/)
- **RSDKv5UExtract v1.4**. 게시자가 제공하는 `RSDKv5Extract.7z`를 풀고 `RSDKv5Extract.exe`와 `RSDKv5.dll`을 같은 폴더에 둡니다. 본편을 선택할 때 필요합니다. [지정 버전 다운로드](https://github.com/Axanery/RSDKv5UExtract/releases/tag/v1.4)
- **Hedge Mod Manager**에서 Sonic Origins를 선택하고 이 게임의 모드 로더를 설치합니다. 게임과 관리자는 패치 파일 생성·교체 중에 닫아 주세요. [모드 관리자](https://github.com/hedge-dev/HedgeModManager) · [HiteModLoader](https://github.com/hedge-dev/HiteModLoader)
- **Gangzi-Origins-v1.0.0-Windows.zip**. 릴리스의 `SHA256SUMS.txt`와 아래 명령의 결과를 비교할 수 있습니다. [릴리스](https://github.com/MelissaJSM/Gangzi-Origins/releases/tag/v1.0.0)

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath ".\Gangzi-Origins-v1.0.0-Windows.zip"
```

## 수동 설치 · 본편 네 작품

1. 릴리스 ZIP을 빈 폴더에 풀고 **Apply.cmd**를 실행합니다.
2. 첫 번째 창에서 Steam의 **SonicOrigins** 폴더를 고릅니다. Steam 라이브러리에서 게임 우클릭 → 관리 → 로컬 파일 보기로 찾을 수 있습니다. 이 폴더에는 `build`와 `image`가 있습니다.
3. 두 번째 창에서 **RSDKv5Extract.exe**를, 세 번째 창에서 **결과를 받을 상위 폴더**를 고릅니다. 패처는 그 아래에 새 `Gangzi-Origins-v1.0.0` 폴더를 만듭니다. 원본 확인, 차이 적용, 결과 해시 확인을 순서대로 수행합니다. 복원 결과는 약 1.55GB이며 임시 작업 공간까지 합쳐 약 3GB의 빈 공간을 권장합니다.
4. 결과의 `Origins` 아래에 작품별 폴더 네 개가 생깁니다. Hedge Mod Manager에서 Sonic Origins의 모드 폴더를 열고, 원하는 작품의 **mod.ini가 들어 있는 폴더 전체**를 복사합니다. 관리자의 목록을 새로 고치고 해당 작품을 체크한 뒤 저장하고 실행합니다.
5. 게임의 한국어 타이틀 로고와 섬 메뉴에서 작품 표지를 확인할 수 있습니다. 네 작품을 함께 사용하려면 네 폴더를 모두 활성화합니다.

| 폴더 이름의 작품 코드 | 게임 |
| --- | --- |
| `S1` | 소닉 1 |
| `CD` | 소닉 CD |
| `S2` | 소닉 2 |
| `S3K` | 소닉 3 & 너클즈 |

모드 관리자에서 선택한 작품의 버전이 **1.0.0**으로 표시됩니다.

**이전 버전에서 갱신할 때**는 관리자를 닫고 기존 작품 폴더를 모드 폴더 밖에 따로 보관한 뒤 새 폴더를 넣으세요. 이전 판의 파일이 섞이면 타이틀 섬 등에서 과거 그림이 나올 수 있습니다. 본편을 해제하려면 관리자의 해당 모드 체크를 끄고 저장합니다.

### 명령으로 한 작품만 만들기

릴리스 ZIP을 푼 폴더에서 실행합니다. 예시의 세 경로는 자신의 위치에 맞게 바꾸세요. `--output`에는 새로 만들 폴더 이름까지 적습니다. 게임 설치 폴더와 이미 존재하는 출력 폴더는 패처가 보호합니다.

```powershell
py -3 .\apply_patch.py --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --extractor "D:\Tools\RSDKv5Extract\RSDKv5Extract.exe" --output "D:\Mods\Gangzi-v1.0.0-S2" --only S2
```

## 수동 설치 · 게임기어

전체 패치를 만들면 `GameGear` 폴더도 생깁니다. 게임기어만 원하면 다음 명령으로 만들 수 있습니다. 이 경우 RSDK 추출기는 필요하지 않습니다.

```powershell
py -3 .\apply_patch.py --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --output "D:\Mods\Gangzi-v1.0.0-GG" --only GameGear
```

게임을 닫고 생성된 **GameGear/Apply.cmd**를 실행합니다. 이 도구는 해당 설치의 원본을 `EverysBackup`에 보관하고 수정된 카트리지를 적용합니다. 기본 Steam 경로가 다르면 생성된 `GameGear` 폴더에서 아래처럼 실행합니다. 원작으로 복구할 때는 같은 게임 경로로 **Restore.cmd**를 사용합니다. 백업은 복원이 끝날 때까지 보관하세요.

```powershell
.\Apply.cmd -GameRoot "D:\SteamLibrary\steamapps\common\SonicOrigins"
.\Restore.cmd -GameRoot "D:\SteamLibrary\steamapps\common\SonicOrigins"
```

첫 줄은 설치, 두 번째 줄은 나중에 복원할 때의 명령입니다. 게임에서 게임기어 항목의 한국어 이름과 선택 카드까지 보려면 본편 팩도 하나 이상 활성화하세요.

## 선택 설정 · 소닉 1과 2의 히나 한복

그래픽 팩에 히나의 변신 그림이 들어 있습니다. 소닉 1·2에서 변신 **후** 달리기와 대기에도 한복을 유지하려면 다음 설정을 추가합니다. 소닉 3 & 너클즈의 슈퍼·하이퍼 한복은 본편 팩에 들어 있습니다.

1. RSDKv4 스크립트 프로젝트의 지정 리비전 ZIP을 받습니다. 패처가 확인하는 SHA-256은 `00fe6f71ebad60bd84599eb8abd1ef6efc658f3f5f0328f9a36e8aadd77b450e`입니다. [지정 리비전 ZIP](https://github.com/RSDKModding/RSDKv4-Script-Decompilation/archive/90756b71106c7200e96c2e007b88254fa20f2fae.zip)
2. 소닉 2는 생성된 소닉 2 모드 폴더에서 아래 명령을 실행합니다. 소닉 1에서는 소닉 1 폴더의 `prepare_s1_hina_costume_text.py`를 사용합니다.

```powershell
py -3 .\tools\prepare_s2_hina_costume_text.py --source "D:\Downloads\RSDKv4-Script-Decompilation-90756b71106c7200e96c2e007b88254fa20f2fae.zip" --output "D:\Mods\HinaSetup-S2"
```

3. 생성된 `Game` 안의 `Sonic1u` 또는 `Sonic2u` 폴더를 게임의 `build/main/projects/exec/SonicOrigins.exe` 옆에 둡니다. `Mod` 안의 `resources`는 해당 작품의 `mod.ini` 옆에 합칩니다. 기존 스크립트 모드가 있으면 두 경로 모두 먼저 백업합니다.
4. 해제할 때는 추가한 게임 쪽 스크립트와 모드 쪽 두 스크립트를 걷어내고, 기존 스크립트가 있었다면 백업을 되돌립니다. 생성한 `Game`과 `Mod` 폴더가 자신이 추가한 파일 목록입니다.

## SHA-256 불일치가 나올 때

오류에 나온 경로가 게임 설치 폴더인지 확인하세요. 이전 게임기어 패치가 이미 적용됐다면 그 버전의 복원 도구로 원본을 되돌린 뒤 패치를 만듭니다. 다른 모드가 원본을 바꿨다면 그 모드의 백업을 먼저 확인합니다. Steam에서 다른 빌드를 제공하는 경우에는 오류에 표시된 작품과 빌드 ID를 알려 주세요. [원본 아카이브 SHA-256](../verification-v1.0.0.json) · [버그 제보](https://github.com/MelissaJSM/Gangzi-Origins/issues)
