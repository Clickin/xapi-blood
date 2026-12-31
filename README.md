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

## 코덱 성능 측정

```sh
blood test --release -k 'encode 1000' --show-output
```

Apple M4, Blood 0.0.25에서 기준 커밋 `463507f`에 0.1.1의 `bench.blood`를 복사하고 두 버전을 번갈아 5회 실행했습니다. 각 실행에서 1,000행 × 3열을 10회 처리한 평균의 중앙값입니다. 할당은 Blood 힙 기준이며 Expat 내부 할당은 제외됩니다.

정수, 한글을 포함한 긴 문자열, 일부 특수 문자를 포함한 짧은 문자열로 합성 문서를 생성합니다. 인코딩은 디코딩한 문서를 입력으로 사용해 긴 문자열이 실제로 힙에 저장된 상태를 측정합니다. 압축은 끄고, 입력 생성과 행 수 및 재인코딩 바이트 검증은 측정에서 제외했습니다. 삭제 행 재정렬이나 값 변환이 필요한 입력에서는 결과가 달라질 수 있습니다.

| 프로필 | 작업 | µs/op 전 → 후 | 할당 횟수 전 → 후 | B/op 전 → 후 |
|---|---|---:|---:|---:|
| Nexacro JSON | 디코딩 | 515 → 374 | 16,174 → 9,144 | 2,973,296 → 1,577,936 |
| Nexacro JSON | 인코딩 | 146 → 131 | 1,044 → 19 | 965,906 → 337,754 |
| Nexacro XML | 디코딩 | 1,753 → 1,343 | 24,072 → 6,024 | 7,415,968 → 1,629,608 |
| Nexacro XML | 인코딩 | 105 → 104 | 24 → 11 | 687,654 → 648,958 |
| XPLATFORM XML | 디코딩 | 2,001 → 1,687 | 23,077 → 6,024 | 8,156,176 → 1,746,424 |
| XPLATFORM XML | 인코딩 | 226 → 147 | 24 → 11 | 716,858 → 678,162 |
| Nexacro SSV | 디코딩 | 287 → 236 | 10,021 → 8,020 | 2,220,904 → 1,228,808 |
| Nexacro SSV | 인코딩 | 73 → 61 | 19 → 4 | 201,899 → 163,099 |
| Nexacro Binary | 디코딩 | 200 → 184 | 6,013 → 6,013 | 1,727,784 → 1,023,784 |
| Nexacro Binary | 인코딩 | 89 → 62 | 1,016 → 8 | 326,592 → 224,576 |

JSON은 작은 객체에서 집합을 만들지 않고 중복 키를 확인합니다. 인코딩은 Java 해시 버킷 순서를 유지하며 한 버퍼에 행을 쓰고 셀 문자열을 빌려 읽습니다. 키가 12개를 넘는 행은 버킷 크기 결정을 위해 출력할 셀을 먼저 셉니다. 디코딩에는 여전히 JSON 트리가 필요합니다.

XML은 Expat 이벤트 버퍼의 소유권을 UTF-8 검증과 함께 문자열로 넘기고, NUL 단위로 토큰을 읽어 일반 행을 결과 맵에 직접 넣습니다. 1차 토큰 최적화에서 두 XML 프로필 모두 디코딩 할당이 8,051회로 줄었고 행 단위 처리로 6,024회까지 줄었습니다. 전체 이벤트 버퍼와 일부 메타데이터 및 원본 행의 요소 트리는 여전히 필요합니다. XPLATFORM 인코딩은 공백에 고정된 문자 참조를 씁니다.

SSV는 레코드와 행의 필드 경계를 순서대로 찾습니다. Binary는 인코딩할 때 맵의 문자열을 빌리고 디코딩할 때 셀에 소유권을 넘깁니다. JSON, SSV, Binary 디코딩은 컬럼 수를 이용해 행 맵 용량을 예약합니다. 출력 버퍼는 첫 데이터셋의 행 수에 따라 최대 약 1 MiB를 미리 예약합니다.

XML과 SSV에서 바이트 벡터에 직접 쓰는 별도 실험에서는 할당량이 줄었으나 XPLATFORM 인코딩이 216 → 278µs, Nexacro SSV가 60 → 85µs로 느려져 제외했습니다. 변경 전후 전체 1,465개 벡터의 JSON 리포트가 일치했습니다.
