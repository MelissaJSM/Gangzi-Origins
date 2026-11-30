# 외부 구성 요소

| 구성 요소 | 프로젝트에서의 용도 | 출처와 고지 |
| --- | --- | --- |
| HiteModLoader | Sonic Origins에서 모드를 읽는 로더와 SDK 인터페이스 | [원 프로젝트](https://github.com/hedge-dev/HiteModLoader) · [MIT 고지](HiteModLoader-MIT.txt) |
| Microsoft Detours | 렌더링 어댑터에 연결한 라이브러리 | [원 프로젝트](https://github.com/microsoft/Detours) · [MIT 고지](Microsoft-Detours-MIT.txt) |
| Hedge Mod Manager | 작품을 개별로 등록하는 수동 설치용 관리자 | [배포처](https://github.com/hedge-dev/HedgeModManager) |
| RSDKv5UExtract v1.4 | 구매한 데이터 아카이브에서 패치 입력을 읽는 외부 도구 | [릴리스](https://github.com/Axanery/RSDKv5UExtract/releases/tag/v1.4) |
| RetroED 및 RSDK 프로젝트 | 애니메이션 형식 대조와 소닉 1·2 한복용 선택 스크립트의 기준 | [RetroED](https://github.com/RSDKModding/RetroED) · [RSDKv4 스크립트](https://github.com/RSDKModding/RSDKv4-Script-Decompilation) |
| Python, Pillow, NumPy | 패치 실행은 Python 표준 라이브러리, 일부 도트 재생성에는 Pillow와 NumPy 사용 | [Python](https://www.python.org/) · [Pillow](https://python-pillow.org/) · [NumPy](https://numpy.org/) |

Steam 패치 ZIP은 CPython과 Tcl/Tk를 포함한 실행 환경을 PyInstaller로 묶고 HiteModLoader를 함께 제공합니다. 실행기의 **구성 요소 고지**에서 라이선스 전문을 볼 수 있습니다. Steam ZIP은 정품 파일에서 필요한 구간을 직접 읽습니다. RSDKv5UExtract는 이전 수동 패치의 제작·적용 및 기존 온라인 설치기에 사용합니다. [Tcl 이용 조건](Tcl-license.terms) · [PyInstaller 라이선스](https://pyinstaller.org/en/stable/license.html) · [로더 배포 원본](https://github.com/thesupersonic16/HedgeModManager/blob/0f7e9aa5f8c84f6a891ec9c2c0b58aae58ec62d3/HedgeModManager/Resources/ModLoader/HiteModLoader.zip)

원작 게임의 실행 파일·데이터 아카이브, 공식 설정화 원본, 게임기어 ROM, 개인 세이브는 각자의 원본 위치에서 관리합니다. 릴리스에는 패치 도구와 프로젝트 추가 파일, 정품 파일에 적용하는 차이 데이터가 들어 있습니다.
