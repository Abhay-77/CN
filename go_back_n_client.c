#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/select.h>

#define SERVER_PORT 9000
#define SERVER_IP "127.0.0.1"
#define PAYLOAD_SIZE 64
#define MAX_FRAMES 16
#define WINDOW_SIZE 4
#define TIMEOUT_SEC 2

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

int main(void) {
    const char *payloads[] = {
        "KTU", "CN", "LAB", "GO", "BACK", "N", "DEMO", "FRAME"
    };
    const int total_frames = (int)(sizeof(payloads) / sizeof(payloads[0]));

    if (total_frames > MAX_FRAMES) {
        fprintf(stderr, "Increase MAX_FRAMES to %d\n", total_frames);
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

    while (base < total_frames) {
        while (next_seq < base + WINDOW_SIZE && next_seq < total_frames) {
            send_frame(sockfd, &server_addr, &frames[next_seq]);
            next_seq++;
        }

        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sockfd, &readfds);

        struct timeval timeout;
        timeout.tv_sec = TIMEOUT_SEC;
        timeout.tv_usec = 0;

        int ready = select(sockfd + 1, &readfds, NULL, NULL, &timeout);
        if (ready < 0) {
            die("select");
        } else if (ready == 0) {
            printf("Timeout waiting for ACK. Resending window starting from frame %d.\n", base);
            next_seq = base;
            continue;
        }

        Ack ack;
        ssize_t bytes = recvfrom(sockfd, &ack, sizeof(ack), 0, NULL, NULL);
        if (bytes < 0) {
            perror("recvfrom");
            continue;
        }

        printf("Received %s ACK for frame %d\n", ack.is_positive ? "positive" : "negative", ack.ack_no);

        if (ack.is_positive && ack.ack_no >= base) {
            base = ack.ack_no + 1;
        } else {
            int restart = ack.ack_no + 1;
            if (restart < base) {
                restart = base;
            }
            printf("Resending starting from frame %d due to negative/duplicate ACK.\n", restart);
            next_seq = restart;
        }
    }

    printf("All frames transmitted and acknowledged. Sender exiting.\n");

    close(sockfd);
    return 0;
}
