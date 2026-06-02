# System Programming Assignments
[2025년 1학기] 시스템프로그래밍 과제 정리



C 언어와 리눅스 시스템 호출을 기반으로 프록시 서버(Proxy Server)를 직접 구현한 시스템프로그래밍 과제 저장소

단순 URL 캐시(Cache) 생성 기능에서 시작해, TCP 소켓(Socket) 통신, HTTP 요청 처리, 실제 웹 서버 응답 전달, 로그 기록, 프로세스(Process) 생성, 세마포어(Semaphore)와 스레드(Thread)를 이용한 동기화까지 단계적으로 확장한 프로젝트이다.

## Environment

```text
Language: C
OS: Ubuntu Linux
Compiler: GCC
Build: Makefile
Library: OpenSSL
```

## Structure

```text
.
├── Proxy1-1
├── Proxy1-2
├── Proxy1-3
├── Proxy2-1
├── Proxy2-2
├── Proxy2-3
├── Proxy2-4
├── Proxy3-1
└── Proxy3-2
```

## Assignment List

| Assignment | Description                                            |
| ---------- | ------------------------------------------------------ |
| Proxy1-1   | URL을 SHA-1 해시(Hash)로 변환하고 캐시 파일을 생성하는 과제이다.            |
| Proxy1-2   | 캐시 파일 존재 여부에 따라 HIT/MISS를 판별하고 로그를 기록하는 과제이다.          |
| Proxy1-3   | `fork()`를 사용해 메인 프로세스와 서브 프로세스를 분리하는 과제이다.             |
| Proxy2-1   | 클라이언트와 서버를 분리하고 TCP 소켓(Socket) 통신으로 URL 요청을 처리하는 과제이다. |
| Proxy2-2   | HTTP 요청에서 Host 값을 추출하고 프록시 서버 형태로 HIT/MISS를 응답하는 과제이다. |
| Proxy2-3   | 실제 웹 서버와 연결해 응답 데이터를 클라이언트에게 전달하고 캐시에 저장하는 과제이다.       |
| Proxy2-4   | 프록시 서버 종료 처리, 자식 프로세스 수 기록, 시그널 처리를 확장한 과제이다.          |
| Proxy3-1   | 세마포어(Semaphore)를 사용해 여러 프로세스의 로그 파일 접근을 동기화하는 과제이다.    |
| Proxy3-2   | 세마포어와 스레드(Thread)를 함께 사용해 로그 처리 구조를 확장한 과제이다.          |

## Build

각 과제 폴더에서 `make` 명령어로 빌드한다.

```bash
cd Proxy1-1
make
```

실행 파일 이름은 과제에 따라 다르다.

```bash
./proxy_cache
```

Proxy2-1은 서버와 클라이언트를 각각 실행한다.

```bash
./server
./client
```

## Cache

캐시 파일은 URL을 SHA-1 해시로 변환한 뒤 생성한다.

```text
~/cache/<hash 앞 3자리>/<hash 나머지 문자열>
```

예시는 다음과 같다.

```text
URL: www.example.com
Cache Path: ~/cache/<dir>/<file>
```

## Log

로그 파일은 기본적으로 다음 경로에 생성된다.

```text
~/logfile/logfile.txt
```

로그에는 캐시 HIT/MISS 결과, 요청 URL, 실행 시간, 프로세스 정보 등이 기록된다.

## Clean

실행 파일은 각 폴더에서 다음 명령어로 삭제할 수 있다.

```bash
make clean
```

캐시와 로그를 초기화하려면 다음 명령어를 사용한다.

```bash
rm -rf ~/cache ~/logfile
```

## Notes

본 저장소는 시스템프로그래밍 과제 제출물을 정리하기 위한 저장소임

각 과제는 이전 과제의 구조를 기반으로 기능을 점진적으로 확장하는 방식이다.

