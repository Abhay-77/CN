#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#define SERVER_PORT 9001
#define PAYLOAD_SIZE 64
#define WINDOW_SIZE 4
#define MAX_FRAMES 64
#define DROP_PROBABILITY 15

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

static int in_window(int seq_no, int base) {
    return seq_no >= base && seq_no < base + WINDOW_SIZE;
}

int main(void) {
    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    Frame frame;
    Ack ack;
    int base = 0;
    int last_seq = -1;
    int last_frame_flag = 0;
    int buffered[MAX_FRAMES] = {0};
    char buffer[MAX_FRAMES][PAYLOAD_SIZE];

    srand((unsigned int)time(NULL));

    sockfd = socket(AF_INET, SOCK_DGRAM, 0);
    if (sockfd < 0) {
        die("socket");
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(SERVER_PORT);

    if (bind(sockfd, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        die("bind");
    }

    printf("Selective Repeat Receiver listening on port %d\n", SERVER_PORT);

    while (1) {
        ssize_t bytes = recvfrom(sockfd, &frame, sizeof(frame), 0,
                                  (struct sockaddr *)&client_addr, &client_len);
        if (bytes < 0) {
            perror("recvfrom");
            continue;
        }

        frame.payload[PAYLOAD_SIZE - 1] = '\0';
        printf("Received frame %d (len=%d, last=%d, data=%s)\n",
               frame.seq_no, frame.payload_len, frame.is_last, frame.payload);

        if (frame.seq_no >= MAX_FRAMES) {
            printf("Frame sequence %d exceeds buffer. Dropping.\n", frame.seq_no);
            continue;
        }

        if (frame.is_last) {
            last_seq = frame.seq_no;
            last_frame_flag = 1;
        }

        if (in_window(frame.seq_no, base)) {
            if (!buffered[frame.seq_no]) {
                memcpy(buffer[frame.seq_no], frame.payload, PAYLOAD_SIZE);
                buffered[frame.seq_no] = 1;
                printf("Buffered frame %d inside window.\n", frame.seq_no);
            } else {
                printf("Duplicate frame %d inside window.\n", frame.seq_no);
            }
            ack.ack_no = frame.seq_no;
            ack.is_positive = 1;
        } else if (frame.seq_no < base) {
            printf("Frame %d already delivered. Sending duplicate ACK.\n", frame.seq_no);
            ack.ack_no = frame.seq_no;
            ack.is_positive = 1;
        } else {
            printf("Frame %d outside current window [%d, %d). Sending NAK.\n",
                   frame.seq_no, base, base + WINDOW_SIZE);
            ack.ack_no = frame.seq_no;
            ack.is_positive = 0;
        }

        int drop = rand() % 100;
        if (drop < DROP_PROBABILITY) {
            printf("Simulating ACK loss for frame %d\n", ack.ack_no);
        } else {
            ssize_t sent = sendto(sockfd, &ack, sizeof(ack), 0,
                                  (struct sockaddr *)&client_addr, client_len);
            if (sent < 0) {
                perror("sendto");
            } else {
                printf("Sent %s ACK for frame %d\n",
                       ack.is_positive ? "positive" : "negative", ack.ack_no);
            }
        }

        while (base < MAX_FRAMES && buffered[base]) {
            printf("Delivering frame %d to network layer (%s).\n", base, buffer[base]);
            buffered[base] = 0;
            base++;
        }

        if (last_frame_flag && last_seq >= 0 && base > last_seq) {
            printf("All frames up to %d delivered. Receiver exiting.\n", last_seq);
            break;
        }
    }

    close(sockfd);
    return 0;
}
