#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/time.h>

#define SERVER_PORT 9001
#define SERVER_IP "127.0.0.1"
#define PAYLOAD_SIZE 64
#define MAX_FRAMES 32
#define WINDOW_SIZE 4
#define SELECT_TIMEOUT_USEC 500000
#define RETRANSMIT_TIMEOUT_SEC 2

typedef struct {
    int seq_no;
    int is_last;
    int payload_len;
    char payload[PAYLOAD_SIZE];
} Frame;

typedef struct {
    int ack_no;
    int is_positive;
} Ack;

static void die(const char *message) {
    perror(message);
    exit(EXIT_FAILURE);
}

static void prepare_frame(Frame *frame, int seq_no, const char *data, int is_last) {
    frame->seq_no = seq_no;
    frame->is_last = is_last;
    frame->payload_len = (int)snprintf(frame->payload, PAYLOAD_SIZE, "%s", data);
}

static void send_frame(int sockfd, const struct sockaddr_in *server_addr, const Frame *frame) {
    ssize_t sent = sendto(sockfd, frame, sizeof(*frame), 0,
                          (const struct sockaddr *)server_addr, sizeof(*server_addr));
    if (sent < 0) {
        die("sendto");
    }
    printf("Sent frame %d (last=%d, data=%s)\n", frame->seq_no, frame->is_last, frame->payload);
}

static double elapsed_seconds(const struct timeval *start, const struct timeval *now) {
    double seconds = (double)(now->tv_sec - start->tv_sec);
    double micros = (double)(now->tv_usec - start->tv_usec) / 1e6;
    return seconds + micros;
}

int main(void) {
    const char *payloads[] = {
        "KTU", "CN", "LAB", "SELECTIVE", "REPEAT", "ARQ", "WINDOW", "DEMO"
    };
    const int total_frames = (int)(sizeof(payloads) / sizeof(payloads[0]));

    if (total_frames > MAX_FRAMES) {
        fprintf(stderr, "Increase MAX_FRAMES to at least %d\n", total_frames);
        return EXIT_FAILURE;
    }

    Frame frames[MAX_FRAMES];
    for (int i = 0; i < total_frames; ++i) {
        prepare_frame(&frames[i], i, payloads[i], i == total_frames - 1);
    }

    int sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        die("socket");
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(SERVER_PORT);
    if (inet_pton(AF_INET, SERVER_IP, &server_addr.sin_addr) <= 0) {
        die("inet_pton");
    }

    int base = 0;
    int next_seq = 0;
    int acked[MAX_FRAMES] = {0};
    int sent[MAX_FRAMES] = {0};
    struct timeval timers[MAX_FRAMES];

    while (base < total_frames) {
        while (next_seq < base + WINDOW_SIZE && next_seq < total_frames) {
            send_frame(sockfd, &server_addr, &frames[next_seq]);
            gettimeofday(&timers[next_seq], NULL);
            sent[next_seq] = 1;
            next_seq++;
        }

        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sockfd, &readfds);

        struct timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = SELECT_TIMEOUT_USEC;

        int ready = select(sockfd + 1, &readfds, NULL, NULL, &tv);
        if (ready < 0) {
            die("select");
        } else if (ready > 0) {
            Ack ack;
            ssize_t bytes = recvfrom(sockfd, &ack, sizeof(ack), 0, NULL, NULL);
            if (bytes < 0) {
                perror("recvfrom");
            } else {
                if (ack.ack_no >= 0 && ack.ack_no < total_frames) {
                    printf("Received %s ACK for frame %d\n",
                           ack.is_positive ? "positive" : "negative", ack.ack_no);
                    if (ack.is_positive) {
                        acked[ack.ack_no] = 1;
                        while (base < total_frames && acked[base]) {
                            base++;
                        }
                    } else {
                        if (sent[ack.ack_no] && !acked[ack.ack_no]) {
                            printf("Retransmitting frame %d due to NAK.\n", ack.ack_no);
                            send_frame(sockfd, &server_addr, &frames[ack.ack_no]);
                            gettimeofday(&timers[ack.ack_no], NULL);
                        }
                    }
                }
            }
        }

        struct timeval now;
        gettimeofday(&now, NULL);
        for (int seq = base; seq < next_seq; ++seq) {
            if (sent[seq] && !acked[seq]) {
                double elapsed = elapsed_seconds(&timers[seq], &now);
                if (elapsed >= RETRANSMIT_TIMEOUT_SEC) {
                    printf("Timeout for frame %d. Retransmitting.\n", seq);
                    send_frame(sockfd, &server_addr, &frames[seq]);
                    gettimeofday(&timers[seq], NULL);
                }
            }
        }
    }

    printf("All frames delivered successfully using Selective Repeat. Sender exiting.\n");

    close(sockfd);
    return 0;
}
