# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 프로젝트 개요

SSH 기반 채팅 서버 프로젝트 (현재 초기 개발 단계). C11 표준을 사용하는 C 프로젝트.

## 빌드 명령어

```bash
# CMake 빌드 디렉토리 생성 및 빌드
cmake -B cmake-build-debug -S .
cmake --build cmake-build-debug

# 실행
./cmake-build-debug/untitled
```

## 기술 스택

- **언어**: C (C11 표준)
- **빌드 시스템**: CMake (최소 버전 4.1)
- **IDE**: CLion

## 코드 작성 가이드라인

### C11 표준 준수
- C11 표준 기능 적극 활용: `_Generic`, `_Static_assert`, `_Alignas`, `<threads.h>`, `<stdatomic.h>`
- 모든 코드는 C11 호환성 유지
- Undefined Behavior 회피

### 멘토링 에이전트
C 프로그래밍 학습이 필요한 경우 `c11-code-mentor` 에이전트 사용 가능. 이 에이전트는:
- 코드를 바로 제공하기보다 개념 설명과 접근 방법을 먼저 제시
- 사용자가 직접 코드를 작성하도록 유도
- C11 고급 기능에 대한 가이드 제공