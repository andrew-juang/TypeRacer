#include "trprotocol.h"
#include <stdio.h>
#include <stdlib.h>
#include <errno.h>
#include <stdint.h>
#include <string.h>
#include <arpa/inet.h>
#include <sys/types.h>
#include <sys/socket.h>


/**
 * Stolen from Beej's guide to networking
 * @param sockfd socket file descriptor
 * @param buf pointer to buffer to send
 * @param len pointer to the length of the buffer
 */
int sendall(int sockfd, void *buf, int *len) {
    int total = 0;
    int bytesLeft = *len;
    int n;

    while (total < *len) {
        n = send(sockfd, buf+total, bytesLeft, 0);
        if (n == -1) break;
        total += n;
        bytesLeft -= n;
    }

    *len = total;

    return n == -1 ? -1 : 0;
}


/**
 * Recieves a specified number of bytes, or else...
 * @param sockfd socket file descriptor
 * @param buf buffer to read into
 * @param n number of bytes to read
 * @return 0 on success, other values on failure (errno?)
 */
int recv_n_bytes(int sockfd, uint8_t *buf, int n) {
    int total = 0;
    int bytesLeft = n;
    int recvd = 0;

    while (total < n) {
        recvd = recv(sockfd, buf+total, bytesLeft, 0);
        if (recvd == -1) return errno;
        if (recvd == 0) return -1;
        total += recvd;
        bytesLeft -= recvd;
    }

    return n == -1 ? errno : 0;
}


/**
 * Receives a packet of type 0, 1, or 4
 * 
 * @param sockfd socket descriptor to receive from
 * @return a packet of type 0, 1, or 4, or NULL on failure
 */
struct TRPacket * recv_types_014(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 6;  // could probably just be 2
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);  // read the size of the packet only
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 4) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 0 && type != 1 && type != 4) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;

    if (type == 0 || type == 1) {
        if (data_size < 6) { free(data); free(ret); return NULL; }
        ret->uname_length = ntohs(*((uint16_t *) (data+4)));  // get the size
        if (6 + ret->uname_length > data_size) { free(data); free(ret); return NULL; }
        ret->username = calloc(1, ret->uname_length + 1);
        memcpy(ret->username, data+6, ret->uname_length);  // copy the username
    }
    free(data);
    return ret;
}


/**
 * Sends a packet of type 0 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_usr_pkt(int sockfd, struct TRPacket *packet) {
    if (packet->type != 0 && packet->type != 1) {  // wrong type
        return -1;
    }

    unsigned int data_size = 6 + packet->uname_length;
    uint8_t *data = malloc(data_size);

    uint16_t _data_size = htons(data_size);
    uint16_t _packet_type = htons(packet->type);
    uint16_t _packet_uname_length = htons(packet->uname_length);

    memcpy(data, &_data_size, 2);                       // size of packet
    memcpy(data+2, &_packet_type, 2);                  // packet type
    memcpy(data+4, &_packet_uname_length, 2);          // length of username
    memcpy(data+6, packet->username, packet->uname_length);  // username

    int sent = sendall(sockfd, data, &data_size);
    free(data);

    return 0;
}


/**
 * Recieves a packet of type 0. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet or NULL on error
 */
struct TRPacket * recv_usr_pkt(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 6;  // could probably just be 2
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);  // read the size of the packet only
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 6) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 0 && type != 1) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;
    ret->uname_length = ntohs(*((uint16_t *) (data+4)));  // get the size
    if (6 + ret->uname_length > data_size) { free(data); free(ret); return NULL; }
    ret->username = calloc(1, ret->uname_length + 1);

    memcpy(ret->username, data+6, ret->uname_length);  // copy the username
    free(data);
    return ret;
}


/**
 * Sends a packet of type 1 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_pjoined_pkt(int sockfd, struct TRPacket *packet) {
    return send_usr_pkt(sockfd, packet);
}


/**
 * Recieves a packet of type 1. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet
 */
struct TRPacket * recv_pjoined_pkt(int sockfd) {
    return recv_usr_pkt(sockfd);
}


/**
 * Sends a packet of type 2 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_typetext_pkt(int sockfd, struct TRPacket *packet) {
    if (packet->type != 2) {  // wrong type
        return -1;
    }

    unsigned int data_size = 6 + packet->text_length;
    uint8_t *data = malloc(data_size);

    uint16_t _data_size = htons(data_size);
    uint16_t _packet_type = htons(packet->type);
    uint16_t _packet_text_length = htons(packet->text_length);

    memcpy(data, &_data_size, 2);                       // size of packet
    memcpy(data+2, &_packet_type, 2);                   // packet type
    memcpy(data+4, &_packet_text_length, 2);            // length of text
    memcpy(data+6, packet->text, packet->text_length);  // the text

    int sent = sendall(sockfd, data, &data_size);
    free(data);

    return 0;
}


/**
 * Recieves a packet of type 2. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet
 */
struct TRPacket * recv_typetext_pkt(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 6;  // could probably just be 2
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);  // read the size of the packet only
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 6) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 2) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;
    ret->text_length = ntohs(*((uint16_t *) (data+4)));  // get the size
    if (6 + ret->text_length > data_size) { free(data); free(ret); return NULL; }
    ret->text = calloc(1, ret->text_length + 1);

    memcpy(ret->text, data+6, ret->text_length);  // copy the text
    free(data);
    return ret;
}


/**
 * Sends a packet of type 3 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_cntdwn_pkt(int sockfd, struct TRPacket *packet) {
    if (packet->type != 3) {  // wrong type
        return -1;
    }

    unsigned int data_size = 6;
    uint8_t *data = malloc(data_size);

    uint16_t _data_size = htons(data_size);
    uint16_t _packet_type = htons(packet->type);
    uint16_t _countdown = htons(packet->countdown);

    memcpy(data, &_data_size, 2);       // size of packet
    memcpy(data+2, &_packet_type, 2);   // packet type
    memcpy(data+4, &_countdown, 2);     // countdown timer

    int sent = sendall(sockfd, data, &data_size);
    free(data);

    return 0;
}


/**
 * Recieves a packet of type 3. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet
 */
struct TRPacket * recv_cntdwn_pkt(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 2;
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);  // read the size of the packet only
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 6) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 3) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;
    ret->countdown = ntohs(*((uint16_t *) (data+4)));  // get the countdown time

    free(data);
    return ret;
}


/**
 * Sends a packet of type 4 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_rstart_pkt(int sockfd, struct TRPacket *packet) {
    if (packet->type != 4) {  // wrong type
        return -1;
    }

    unsigned int data_size = 4;
    uint8_t *data = malloc(data_size);

    uint16_t _data_size = htons(data_size);
    uint16_t _packet_type = htons(packet->type);

    memcpy(data, &_data_size, 2);
    memcpy(data+2, &_packet_type, 2);

    int sent = sendall(sockfd, data, &data_size);
    free(data);

    return 0;
}


/**
 * Recieves a packet of type 4. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet
 */
struct TRPacket * recv_rstart_pkt(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 2;
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 4) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 4) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;

    free(data);
    return ret;
}


/**
 * Sends a packet of type 5 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_progress_pkt(int sockfd, struct TRPacket *packet) {
    if (packet->type != 5) {  // wrong type
        return -1;
    }

    unsigned int data_size = 10 + packet->puname_length;
    uint8_t *data = malloc(data_size);

    uint16_t _data_size = htons(data_size);
    uint16_t _packet_type = htons(packet->type);
    uint16_t _packet_puname_length = htons(packet->puname_length);
    uint16_t _packet_progress = htons(packet->progress);
    uint16_t _packet_wpm = htons(packet->wpm);

    memcpy(data, &_data_size, 2);                                   // size of packet
    memcpy(data+2, &_packet_type, 2);                               // packet type
    memcpy(data+4, &_packet_puname_length, 2);                      // length of username
    memcpy(data+6, &_packet_progress, 2);                           // Progress
    memcpy(data+8, &_packet_wpm, 2);                                // WPM
    memcpy(data+10, packet->prog_username, packet->puname_length);  // username

    int sent = sendall(sockfd, data, &data_size);
    free(data);

    return 0;
}


/**
 * Recieves a packet of type 6. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet
 */
struct TRPacket * recv_progress_pkt(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 2;  // just enough for the data size
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);  // read the size of the packet only
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 10) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 5) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;
    ret->puname_length = ntohs(*((uint16_t *) (data+4)));
    ret->progress = ntohs(*((uint16_t *) (data+6)));
    ret->wpm = ntohs(*((uint16_t *) (data+8)));

    if (10 + ret->puname_length > data_size) { free(data); free(ret); return NULL; }
    ret->prog_username = calloc(1, ret->puname_length + 1);
    memcpy(ret->prog_username, data+10, ret->puname_length);  // copy the username
    free(data);
    return ret;
}


/**
 * Sends a packet of type 6 through a socket. Checks
 * if packet type is correct before sending.
 * 
 * @param sockfd socket descriptor
 * @param packet packet to send
 * @return 0 on success, other values on failure
 */
int send_urhost_pkt(int sockfd, struct TRPacket *packet) {
    if (packet->type != 6) {  // wrong type
        return -1;
    }

    unsigned int data_size = 6;
    uint8_t *data = malloc(data_size);

    uint16_t _data_size = htons(data_size);
    uint16_t _packet_type = htons(packet->type);
    uint16_t _host = htons(packet->host);

    memcpy(data, &_data_size, 2);
    memcpy(data+2, &_packet_type, 2);
    memcpy(data+4, &_host, 2);

    int sent = sendall(sockfd, data, &data_size);
    free(data);

    return 0;
}


/**
 * Recieves a packet of type 6. Allocates memory for packet
 * and returns a pointer to it.
 *
 * @return pointer to recieved packet
 */
struct TRPacket * recv_urhost_pkt(int sockfd) {
    struct TRPacket *ret = calloc(1, sizeof(struct TRPacket));
    unsigned int data_size = 2;
    uint8_t *data = calloc(1, data_size);

    int _read = recv_n_bytes(sockfd, data, 2);
    if (_read != 0) { free(data); free(ret); return NULL; }
    data_size = ntohs(*((uint16_t *) data));  // conversion magic
    if (data_size < 6) { free(data); free(ret); return NULL; }

    data = realloc(data, data_size);
    _read = recv_n_bytes(sockfd, data+2, data_size-2);  // read the rest
    if (_read != 0) { free(data); free(ret); return NULL; }

    unsigned int type = ntohs(*((uint16_t *) (data+2)));  // get the type
    if (type != 6) {  // wrong type
        free(data);
        free(ret);
        return NULL;
    }

    ret->type = type;
    ret->host = ntohs(*((uint16_t *) (data+4)));  // get the host status

    free(data);
    return ret;
}


/**
 * Prints a TRPacket packet
 * @param packet Packet to be printed
 * @param rs Received (0), or sent (1)
 */
void print_packet(struct TRPacket *packet, int rs) {
    if (rs) printf("Sent ");
    else printf("Received ");
    printf("TRPacket: type=%d ", packet->type);

    switch (packet->type)
    {
    case 0:
    case 1:
        printf("uname_length=%d username=%s", packet->uname_length, packet->username);
        break;

    case 2:
        printf("text_length=%d text=%s", packet->text_length, packet->text);
        break;

    case 3:
        printf("countdown=%d", packet->countdown);
        break;

    case 5:
        printf("puname_length=%d prog_username=%s progress=%d wpm=%d",
                packet->puname_length, packet->prog_username, packet->progress, packet->wpm);
        break;

    case 6:
        printf("host=%d", packet->host);

    default:
        break;
    }

    printf("\n");
}


#if 0
/**
 * Runs tests on the trprotocol library
 */
int main() {
    struct TRPacket *type_0 = calloc(1, sizeof(struct TRPacket));

    type_0->type = 0;
    type_0->uname_length = 11;
    type_0->username = "Hello there";

    print_packet(type_0);
    free(type_0);

    return 0;
}
#endif
