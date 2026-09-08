# 새 컴퓨터에서 DirectX 12 시작하기

**결론부터: DirectX SDK 라는 걸 따로 받지 않는다.**

DirectX 12는 Windows에 이미 들어 있고, 개발에 필요한 헤더와 라이브러리는 **Windows SDK**에 들어 있다. 그 Windows SDK는 **Visual Studio를 설치할 때 같이 깔린다.**

검색하면 나오는 "DirectX SDK (June 2010)"는 **받으면 안 된다.** 2012년에 폐기됐고, 거기 들어 있던 `D3DX`(`d3dx9.h`, `D3DXMatrixPerspectiveFovLH`, `D3DXCreateTextureFromFile`…)는 지금 Windows SDK에 아예 없다. 옛날 튜토리얼을 따라 하다 `d3dx12.h`가 아닌 `d3dx9.h`를 찾게 되면 그 길로 들어선 것이다.

---

## 1. 설치 (10분)

### Visual Studio 2022

[visualstudio.microsoft.com](https://visualstudio.microsoft.com/) → Community(무료)면 충분하다.

설치 관리자에서 워크로드 **딱 하나**만 체크한다:

> ☑ **C++를 사용한 데스크톱 개발**
> (영문: Desktop development with C++)

오른쪽 "설치 세부 정보"에 **Windows 11 SDK**가 자동으로 포함돼 있는지만 확인하면 된다. 그게 DirectX 12의 실체다.

이걸로 끝이다. 다른 워크로드는 이 코스에 필요 없다.

### 그래픽 도구 (디버그 레이어)

이건 Visual Studio가 아니라 **Windows의 선택적 기능**이다. 없으면 디버그 레이어가 안 켜진다 — `D3D12GetDebugInterface`가 실패한다.

> 설정 → 시스템 → **선택적 기능** → 기능 추가 → **그래픽 도구** 검색 → 설치

이 코스 `03_debug_layer`가 실제로 이걸 확인해 준다. 안 깔려 있으면 이렇게 나온다:

```
디버그 레이어 : 못 켰다 (그래픽 도구가 설치되지 않았다)
```

**건너뛰지 마라.** D3D12는 틀린 호출을 해도 에러를 안 낸다. 화면만 까맣게 나온다. 디버그 레이어가 그 이유를 문장으로 알려 주는 유일한 수단이다.

### 그래픽 드라이버

GPU 제조사 사이트에서 최신 드라이버를 받는다. Windows Update가 주는 드라이버는 D3D12 기능 지원이 뒤처져 있는 경우가 있다.

- NVIDIA → [nvidia.co.kr/drivers](https://www.nvidia.co.kr/Download/index.aspx)
- AMD → [amd.com/support](https://www.amd.com/en/support)
- Intel → [intel.co.kr 드라이버 지원 도우미](https://www.intel.co.kr/content/www/kr/ko/support/detect.html)

---

## 2. 되는지 확인 (3분)

### 이 코스로 확인하는 법

```
cd directx12\typing
build.bat 03
```

이렇게 나오면 전부 정상이다:

```
디버그 레이어 : 켰다
어댑터    : NVIDIA GeForce RTX 4060 Ti
전용 VRAM : 7949 MB
디바이스  : 생성 완료

--- 일부러 틀린 호출을 하나 해 본다 ---
결과 : 실패 — 예상대로다 (hr=0x80070057)

디버그 레이어가 남긴 말 :
  [에러] ID3D12Device::CreateDescriptorHeap: ... cannot include ... SHADER_VISIBLE ...
```

마지막 `[에러]` 줄이 안 나오면 그래픽 도구가 안 깔린 것이다.

### Windows 도구로 확인하는 법

`Win+R` → `dxdiag` → **디스플레이** 탭

- **기능 수준(Feature Levels)** 에 `12_1` 이상이 있으면 D3D12를 쓸 수 있다
- **드라이버 모델** 이 `WDDM 2.0` 이상이어야 한다

D3D12는 **기능 수준 11_0** 부터 돌아간다. 2012년 이후 GPU면 대체로 된다. 이 코스도 `D3D_FEATURE_LEVEL_11_0`으로 디바이스를 만든다 — 낮게 잡아 두고 실제 능력은 만든 뒤에 물어보는 것이 정석이다.

---

## 3. 코드에서 실제로 필요한 것

### 헤더 세 개

```cpp
#include <d3d12.h>       // 디바이스, 커맨드 리스트, 리소스 — 그리는 쪽
#include <dxgi1_6.h>     // 어댑터, 스왑체인 — OS·화면과 붙는 쪽
#include <wrl/client.h>  // ComPtr — COM 참조 카운트를 대신 세 준다
```

`d3dcompiler.h`는 HLSL을 런타임에 컴파일할 때 추가한다(12단계).

### 라이브러리 네 개

```
d3d12.lib  dxgi.lib  d3dcompiler.lib  dxguid.lib
```

전부 Windows SDK에 있다. 이 코스는 `build.bat`과 `.vcxproj` 양쪽에 이미 걸어 뒀다.

`dxguid.lib`를 빼먹으면 `IID_ID3D12Device` 같은 GUID 심볼에서 `LNK2001`이 난다. 이유를 모르면 한참 헤매는 자리다.

### 컴파일 옵션

| 옵션 | 왜 |
|---|---|
| `/std:c++17` | 이 코스가 쓰는 표준 |
| `/EHsc` | 예외. `Check()`가 던진다 |
| `/utf-8` | 소스가 UTF-8이다. 없으면 한글 주석에서 `C4819`가 쏟아진다 |
| `/DUNICODE /D_UNICODE` | `...W` 계열 Win32 API를 쓴다 |
| `/Zi` | 디버그 정보. PIX와 디버거가 읽는다 |

### 안 해도 되는 것

- **DirectX SDK 설치** — 필요 없다. 오히려 해가 된다
- **`DXSDK_DIR` 환경 변수** — 설정할 이유가 없다
- **`d3dx12.h` 내려받기** — 편의 헬퍼일 뿐 필수가 아니다. 이 코스는 안 쓴다.
  (구조체를 직접 채우는 편이 "무슨 필드가 있는지"를 배우는 데 낫다)
- **NuGet 패키지** — Agility SDK로 최신 D3D12 기능을 쓸 때만 필요하다

---

## 4. 있으면 좋은 것

### PIX for Windows (무료)

[devblogs.microsoft.com/pix](https://devblogs.microsoft.com/pix/download/) — GPU 캡처 도구다.

프레임 하나를 통째로 잡아서 드로우 콜을 하나씩 되짚고, 그 시점의 리소스 내용과 파이프라인 상태를 볼 수 있다. **"화면은 나오는데 왜 이렇게 나오는지 모르겠다"** 를 푸는 유일한 방법이다.

이 코스가 `/Zi`와 `D3DCOMPILE_DEBUG`를 켜 두는 이유가 이것이다 — 그래야 PIX가 HLSL 원본을 짚어 준다.

### Visual Studio 그래픽 디버거

PIX보다 기능은 적지만 VS 안에서 바로 된다. `디버그 → 그래픽 → 그래픽 디버깅 시작` (Alt+F5).

---

## 5. 이 PC에서 확인한 환경

문서를 쓰면서 실제로 확인한 값이다. 참고용.

| | |
|---|---|
| OS | Windows 11 Home (10.0.26200) |
| Visual Studio | Professional 2022, 17.14.36603.0 |
| Windows SDK | 10.0.26100.0 |
| 디버그 레이어 | `D3D12SDKLayers.dll` 있음 → 그래픽 도구 설치됨 |
| GPU | NVIDIA GeForce RTX 4060 Ti (드라이버 32.0.15.8157) |
| 라이브러리 위치 | `C:\Program Files (x86)\Windows Kits\10\Lib\10.0.26100.0\um\x64\d3d12.lib` |

---

## 6. 처음에 걸리는 것들

**`d3d12.h`를 못 찾는다**
→ Windows SDK가 안 깔렸다. VS 설치 관리자에서 "C++를 사용한 데스크톱 개발"을 확인하라.

**`LNK2001: IID_ID3D12Device`**
→ `dxguid.lib`를 안 걸었다.

**`C4819` 경고가 쏟아진다**
→ `/utf-8`을 안 줬다.

**`D3D12CreateDevice`가 `DXGI_ERROR_UNSUPPORTED`**
→ GPU나 드라이버가 D3D12를 지원하지 않는다. `dxdiag`로 기능 수준을 확인하라.
→ 급하면 WARP(소프트웨어 렌더러)로 돌릴 수는 있다. `IDXGIFactory::EnumWarpAdapter`.

**어댑터가 이상하게 여러 개 열거된다**
→ 정상일 수 있다. 원격 데스크톱·화면 공유·VR 런타임이 가상 디스플레이 드라이버를 깔면 어댑터가 늘어난다.
   (이 PC에도 Parsec·Virtual Desktop·Meta 것이 잡혀 실제 GPU는 하나인데 어댑터는 여러 개다)
→ 그래서 이 코스는 `EnumAdapterByGpuPreference(HIGH_PERFORMANCE)`로 OS에 맡긴다.

**F5로만 셰이더 파일을 못 찾는다**
→ 작업 디렉터리 문제다. 셰이더 경로는 실행 파일 기준이 아니라 **작업 디렉터리 기준**이다.
   이 코스의 `.vcxproj`는 `LocalDebuggerWorkingDirectory`를 단계 폴더로 잡아 뒀다.
