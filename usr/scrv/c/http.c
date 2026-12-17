#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>

int main() {
    int sockfd, newsock;
    struct sockaddr_in addr;
    char buffer[1024];
    const char *response = "HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nHello from Dreamcast!\n";

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) { perror("socket"); return 1; }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    listen(sockfd, 1);
    printf("Servidor HTTP rodando na porta 8080...\n");

    while (1) {
        socklen_t len = sizeof(addr);
        newsock = accept(sockfd, (struct sockaddr*)&addr, &len);
        if (newsock >= 0) {
            read(newsock, buffer, sizeof(buffer)-1);
            write(newsock, response, strlen(response));
            close(newsock);
            printf("Requisição atendida de %s\n", inet_ntoa(addr.sin_addr));
        }
    }

    close(sockfd);
    return 0;
}

