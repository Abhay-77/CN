#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#define SERVER_PORT 9000
#define PAYLOAD_SIZE 64
#define DROP_PROBABILITY 20  /* Percentage chance to drop an ACK intentionally */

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

int main(void) {
    int sockfd;
    struct sockaddr_in server_addr, client_addr;
    socklen_t client_len = sizeof(client_addr);
    Frame frame;
    Ack ack;
    int expected_seq = 0;
    int last_in_order = -1;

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

    printf("Go-Back-N Receiver listening on port %d\n", SERVER_PORT);

    while (1) {
        ssize_t bytes = recvfrom(sockfd, &frame, sizeof(frame), 0,
                                  (struct sockaddr *)&client_addr, &client_len);
        if (bytes < 0) {
            perror("recvfrom");
            continue;
        }

        frame.payload[PAYLOAD_SIZE - 1] = '\0';
        printf("Received frame %d (len=%d, data=%s, is_last=%d)\n",
               frame.seq_no, frame.payload_len, frame.payload, frame.is_last);

        if (frame.seq_no == expected_seq) {
            printf("Frame %d in order. Delivering to network layer.\n", frame.seq_no);
            last_in_order = frame.seq_no;
            expected_seq++;
            ack.ack_no = frame.seq_no;
            ack.is_positive = 1;
        } else {
            printf("Frame %d out of order. Expecting %d.\n", frame.seq_no, expected_seq);
            ack.ack_no = last_in_order;
            ack.is_positive = 0;
        }

        int drop = rand() % 100;
        if (drop < DROP_PROBABILITY) {
            printf("Simulating ACK loss for ACK %d\n", ack.ack_no);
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

        if (frame.is_last && frame.seq_no == last_in_order) {
            printf("All frames received. Shutting down receiver.\n");
            break;
        }
    }

    close(sockfd);
    return 0;
}
