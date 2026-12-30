# xapi-blood

Blood로 작성한 Nexacro 및 XPLATFORM Dataset 코덱과 [xapi-conformance](https://github.com/Clickin/xapi-conformance) 1.0용 JSON Lines 어댑터입니다. XML, JSON, SSV, PlatformBinary를 읽고 쓰며 `FF AD`로 시작하는 zlib 전송을 지원합니다.

## 빌드

macOS arm64에서 Blood 0.0.25와 Xcode Command Line Tools로 검증했습니다. `native.c`는 XML 이벤트 파싱에 Expat, 압축에 zlib, UTC 날짜 변환에 시스템 C 라이브러리를 사용합니다. 빌드 시 해당 헤더와 라이브러리가 필요합니다.

```sh
blood check
blood lint
blood test
blood build --release -o xapi_blood
```

## 사용법

`xapi_blood`는 표준 입력에서 한 줄에 요청 하나를 읽고 표준 출력에 JSON 한 줄을 씁니다. `capabilities`, `decode`, `encode`, `roundtrip`을 지원합니다.

```sh
echo '{"operation":"decode","profile":"nexacro-json-1.0","input":{"encoding":"base64","data":"eyJ2ZXJzaW9uIjoiMS4wIn0="}}' | ./xapi_blood
```

```json
{"ok":true,"value":{"parameters":[],"datasets":[],"wire":{"version":"1.0"}}}
```

Blood에서 직접 사용할 때는 `provide { Native }` 범위에서 `decode(profile, bytes)?`로 `Document`를 얻고 `encode(profile, doc, zlib)?`로 직렬화합니다. 공개 모델은 [model.blood](model.blood), 실행 가능한 예시는 [tests.blood](tests.blood)에 있습니다.

- `Cell.text`의 `.Some("")`은 빈 문자열이고 `.None`은 null입니다. 누락된 셀은 `missing`으로 구분합니다.
- `Row.kind`는 N, I, U, D 중 하나입니다. 수정 전 값은 `Row.original`에 보관합니다. 직접 인코딩할 때는 행 상태를 유지하고 삭제 행을 마지막에 씁니다.
- 어댑터의 canonical 입력에서 `saveType`은 데이터셋, 문서 순서로 적용하며 기본값은 2(NORMAL)입니다. 원본과 삭제 행을 함께 보내려면 1(ALL)을 지정합니다.
- 디코더는 압축을 자동 감지합니다. 어댑터 출력의 압축 여부는 `options.zlib`로 선택합니다.

## 적합성 검증

[xapi-conformance 136b5c7](https://github.com/Clickin/xapi-conformance/tree/136b5c79b93c24f6a345d4590004252b717f2d55)의 전체 벡터 1,465건을 통과했습니다.

| 프로필 | 통과 |
| --- | ---: |
| nexacro-xml-4000 | 342 |
| xplatform-xml-5000 | 259 |
| nexacro-json-1.0 | 239 |
| nexacro-ssv | 237 |
| xplatform-ssv | 236 |
| nexacro-binary-5000 | 77 |
| xplatform-binary-5000 | 75 |

동일한 버전의 테스트 저장소를 옆 디렉터리에 두고 빌드 후 실행합니다. Go 러너는 테스트에만 필요합니다.

```sh
cd ../xapi-conformance
go run ./cmd/xapi-validate -vectors vectors
go run ./cmd/xapi-runner -vectors vectors -suite all -command ../xapi-blood/xapi_blood
```

## 범위와 제한

문서를 메모리에 올려 처리합니다. 디코딩 입력과 압축 해제 결과는 각각 최대 10 MiB이며, XML은 DTD를 거부하고 깊이를 128로 제한합니다. JSON 최대 깊이는 64입니다. stdio 요청은 한 줄당 최대 32 MiB입니다. 이 제한이 프로세스의 전체 메모리 사용량을 보장하지는 않습니다.

테스트 벡터 밖의 드라이버별 변환 동작과 다른 운영체제에서의 빌드는 검증하지 않았습니다.

## 인코딩 성능 측정

```sh
blood test --release -k 'encode 1000' --show-output
```

`bench.blood`는 정수 한 열과 문자열 두 열로 구성한 1,000행 문서를 사용합니다. 각 프로필에서 압축 없이 인코딩과 디코딩을 한 번 확인한 뒤 10회 인코딩의 평균 시간(µs), 힙 할당 횟수와 할당 바이트 수를 출력합니다. 문서 생성과 stdio 통신은 측정에서 제외합니다. 값 변환이나 삭제 행 재정렬이 필요한 문서는 추가 작업이 발생합니다.
