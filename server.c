#include "server.h"
#include <stdio.h>
#include <stdlib.h>
#include <libssh/server.h>

// 인증 처리 (패스워드 없이 모든 접속 허용)
static int handle_auth(ssh_session session) {
    ssh_message msg;

    // 타임아웃 설정 (10초)
    while ((msg = ssh_message_get(session)) != NULL) {
        int type = ssh_message_type(msg);
        int subtype = ssh_message_subtype(msg);

        if (type == SSH_REQUEST_AUTH) {
            switch (subtype) {
                case SSH_AUTH_METHOD_NONE:
                case SSH_AUTH_METHOD_PASSWORD:
                    // 모든 인증 승인!
                    ssh_message_auth_reply_success(msg, 0);
                    ssh_message_free(msg);
                    return 0;
                default:
                    // 다른 방식은 거부하고 password 방식 제안
                    ssh_message_auth_set_methods(msg, SSH_AUTH_METHOD_PASSWORD);
                    ssh_message_reply_default(msg);
                    break;
            }
        } else {
            ssh_message_reply_default(msg);
        }
        ssh_message_free(msg);
    }

    return -1;
}

// 채널 열기 요청 처리
static ssh_channel handle_channel_open(ssh_session session) {
    ssh_message msg;
    ssh_channel channel = NULL;

    while ((msg = ssh_message_get(session)) != NULL) {
        int type = ssh_message_type(msg);
        int subtype = ssh_message_subtype(msg);

        if (type == SSH_REQUEST_CHANNEL_OPEN &&
            subtype == SSH_CHANNEL_SESSION) {
            channel = ssh_message_channel_request_open_reply_accept(msg);
            ssh_message_free(msg);
            break;
        }

        ssh_message_reply_default(msg);
        ssh_message_free(msg);
    }

    return channel;
}

// 셸/PTY 요청 처리 (터미널 크기 반환)
static int handle_shell_request(ssh_session session, ssh_channel channel, term_size_t *term_size) {
    ssh_message msg;

    // 기본값 설정
    term_size->rows = 24;
    term_size->cols = 80;

    while ((msg = ssh_message_get(session)) != NULL) {
        int type = ssh_message_type(msg);
        int subtype = ssh_message_subtype(msg);

        if (type == SSH_REQUEST_CHANNEL) {
            // PTY 요청 - 터미널 크기 추출
            if (subtype == SSH_CHANNEL_REQUEST_PTY) {
                term_size->cols = ssh_message_channel_request_pty_width(msg);
                term_size->rows = ssh_message_channel_request_pty_height(msg);
                ssh_message_channel_request_reply_success(msg);
                ssh_message_free(msg);
                continue;
            }

            // shell 요청 - 완료
            if (subtype == SSH_CHANNEL_REQUEST_SHELL) {
                ssh_message_channel_request_reply_success(msg);
                ssh_message_free(msg);
                return 0;
            }
        }

        ssh_message_reply_default(msg);
        ssh_message_free(msg);
    }

    return -1;
}

ssh_bind server_init(int port) {
    ssh_bind bind = ssh_bind_new();
    if (!bind) {
        fprintf(stderr, "ssh_bind_new() 실패\n");
        return NULL;
    }

    // 포트 설정
    ssh_bind_options_set(bind, SSH_BIND_OPTIONS_BINDPORT, &port);

    // RSA 키 파일 설정 (서버 호스트 키)
    // TODO: 키 파일 경로 설정 필요
    ssh_bind_options_set(bind, SSH_BIND_OPTIONS_RSAKEY, "./ssh_host_rsa_key");

    // 바인드 및 리슨
    if (ssh_bind_listen(bind) < 0) {
        fprintf(stderr, "ssh_bind_listen() 실패: %s\n", ssh_get_error(bind));
        ssh_bind_free(bind);
        return NULL;
    }

    printf("SSH 서버 시작 (포트: %d)\n", port);
    return bind;
}

void server_cleanup(ssh_bind bind) {
    if (bind) {
        ssh_bind_free(bind);
    }
}

ssh_session server_accept(ssh_bind bind) {
    ssh_session session = ssh_new();
    if (!session) {
        return NULL;
    }

    if (ssh_bind_accept(bind, session) != SSH_OK) {
        fprintf(stderr, "ssh_bind_accept() 실패: %s\n", ssh_get_error(bind));
        ssh_free(session);
        return NULL;
    }

    return session;
}

ssh_channel server_open_channel(ssh_session session, term_size_t *term_size) {
    // 1. SSH 키 교환 (핸드셰이크)
    if (ssh_handle_key_exchange(session) != SSH_OK) {
        fprintf(stderr, "키 교환 실패: %s\n", ssh_get_error(session));
        return NULL;
    }

    // 2. 인증 처리 (패스워드 없이 모두 허용)
    if (handle_auth(session) < 0) {
        fprintf(stderr, "인증 실패\n");
        return NULL;
    }

    // 3. 채널 열기
    ssh_channel channel = handle_channel_open(session);
    if (!channel) {
        fprintf(stderr, "채널 열기 실패\n");
        return NULL;
    }

    // 4. 셸 요청 처리 (터미널 크기 받아옴)
    if (handle_shell_request(session, channel, term_size) < 0) {
        fprintf(stderr, "셸 요청 실패\n");
        ssh_channel_free(channel);
        return NULL;
    }

    return channel;
}
