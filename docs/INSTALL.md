# Windows에서 설치하고 복원하기

## 처음 설치하기

Windows 10·11 64비트용입니다. Steam에서 **Sonic Origins와 Plus 확장팩**을 설치하고 게임 속성에서 언어를 **한국어**로 설정하세요. 확인한 Steam 빌드는 `12197262`입니다.

1. 게임과 열려 있는 모드 관리자를 닫고 **GangziOrigins_Steam_v1.0.0_GitHub.zip**을 받습니다. [Steam판 패치 ZIP 다운로드](https://github.com/MelissaJSM/Gangzi-Origins/releases/download/v1.0.0/GangziOrigins_Steam_v1.0.0_GitHub.zip)
2. ZIP을 새 폴더에 **모두 압축 해제**하세요. **GangziOrigins.exe**, **patches.zip**, **_internal** 폴더를 같은 위치에 둡니다.
3. **GangziOrigins.exe**를 열고 **Steam 게임 폴더**를 확인한 뒤 **패치 설치**를 누릅니다. 빈칸이면 Steam 라이브러리에서 게임 우클릭 → **관리 → 로컬 파일 보기**로 연 `SonicOrigins` 폴더를 **폴더 선택**으로 지정하세요.
4. 완료되면 **모드 실행**을 누릅니다. 이후에는 Steam 라이브러리의 **플레이**로도 시작할 수 있습니다. 본편 네 작품과 게임기어가 한 번에 적용됩니다.

**파일 확인**은 동봉된 패치와 정품 파일을 검사합니다. 설치 후에는 적용된 모드 파일도 검사합니다. ZIP을 한 번 받으면 패치 설치·파일 확인·복원에는 인터넷 연결이나 별도로 설치할 프로그램이 필요하지 않습니다.

**원본 복원**은 게임을 닫고 누르세요. 게임 폴더의 `GangziOrigins-Setup`에 보관한 백업으로 설치 직전 상태를 복원합니다. 복원이 끝날 때까지 이 폴더를 보관하세요. 설치가 중단되면 먼저 **원본 복원**을 한 뒤 다시 설치할 수 있습니다.

**이전 v1.0.0을 설치했다면** 강지 CD 시간 이동과 강지 3 히나 수정이 들어간 ZIP을 다시 받아 새 폴더에 모두 풀어 주세요. 게임을 닫고 새 **GangziOrigins.exe**에서 이전과 같은 Steam 게임 폴더를 선택합니다. **원본 복원**을 누르고 완료 메시지를 확인한 뒤, 같은 창에서 **패치 설치**를 누르세요.

**다른 모드를 사용 중일 때** 호환되는 HiteModLoader 프로필에는 기존 모드와 함께 등록합니다. 설치 후 프로필이나 모드 파일을 직접 수정한 경우 바뀐 파일을 따로 보관하고 설치 당시 상태에서 복원하세요. 다른 로더를 쓰거나 모드 프로필이 게임 폴더 밖에 있다면 아래 수동 설치 절차로 필요한 작품을 고를 수 있습니다.

## 수동 설치 · 작품별 선택

실행기에서 수동 설치를 안내하거나 작품을 개별로 등록하려면 위 Steam ZIP에 들어 있는 `patches.zip`을 사용하세요. 이 절차에는 Python 3.11 이상과 저장소의 수동 패치 도구가 필요합니다. 도구 소스를 압축 해제하고 `tools` 폴더가 보이는 위치에서 PowerShell을 여세요. [수동 도구 소스 ZIP](https://github.com/MelissaJSM/Gangzi-Origins/archive/9d9901b37a66e3d81139345bdea8143b48db9edf.zip) · [Windows용 Python](https://www.python.org/downloads/windows/)

1. 게임과 모드 관리자를 닫습니다. 예시의 `--patch`에는 Steam ZIP을 풀어 꺼낸 `patches.zip`의 경로를, `--game`에는 Steam에서 **관리 → 로컬 파일 보기**로 연 게임 폴더를 지정하세요. `--output`은 게임 폴더 밖에 새로 만들 폴더입니다.

   ```powershell
   py -3 .\tools\apply_patch.py --patch "D:\GangziOrigins\patches.zip" --game "D:\SteamLibrary\steamapps\common\SonicOrigins" --output "D:\Mods\Gangzi-v1.0.0-S2" --only S2
   ```

2. `--only`에는 소닉 1은 `S1`, 소닉 CD는 `CD`, 소닉 2는 `S2`, 소닉 3 & 너클즈는 `S3K`, 게임기어는 `GameGear`를 지정합니다. 전체 파일을 만들려면 `--only S2`를 생략하세요.
3. **본편**은 결과의 `Origins` 아래에서 원하는 작품의 `mod.ini`가 들어 있는 폴더 전체를 Hedge Mod Manager의 Sonic Origins 모드 폴더로 복사하세요. 관리자의 목록을 새로 고치고 해당 작품을 체크한 뒤 저장합니다. 이전 버전의 작품 폴더가 있으면 먼저 모드 폴더 밖에 보관하세요. 해제할 때는 관리자의 해당 모드 체크를 끄고 저장합니다. [Hedge Mod Manager](https://github.com/hedge-dev/HedgeModManager)
4. **게임기어**는 생성된 `GameGear` 폴더에서 **Apply.cmd**로 적용하고 **Restore.cmd**로 복원합니다. 다른 Steam 라이브러리를 쓰는 경우 같은 게임 폴더를 지정하세요. 복원용 원본은 게임 폴더의 `EverysBackup`에 보관됩니다.

   ```powershell
   .\Apply.cmd -GameRoot "D:\SteamLibrary\steamapps\common\SonicOrigins"
   .\Restore.cmd -GameRoot "D:\SteamLibrary\steamapps\common\SonicOrigins"
   ```

게임기어 선택 화면에서 한국어 이름과 교체한 카드를 보려면 본편 팩도 하나 이상 활성화하세요.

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
