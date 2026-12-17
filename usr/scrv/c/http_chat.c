#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <ctype.h>
#include <time.h>
#define PORT 2001
#define CHAT_FILE "chat.txt"

void url_decode(char *src, char *dest) {
    char a, b;
    while (*src) {
        if ((*src == '%') &&
            ((a = src[1]) && (b = src[2])) &&
            isxdigit(a) && isxdigit(b)) {
            a = (a >= 'A') ? (a & 0xdf) - 'A' + 10 : a - '0';
            b = (b >= 'A') ? (b & 0xdf) - 'A' + 10 : b - '0';
            *dest++ = 16 * a + b;
            src += 3;
        } else if (*src == '+') {
            *dest++ = ' ';
            src++;
        } else {
            *dest++ = *src++;
        }
    }
    *dest = '\0';
}

void append_message(const char *msg) {
    FILE *f = fopen(CHAT_FILE, "a");
    if (f) {
        time_t now = time(NULL);
        struct tm *tm_info = localtime(&now);
        char timestamp[16];
        strftime(timestamp, sizeof(timestamp), "%H:%M:%S", tm_info);
        fprintf(f, "<p style='text-align:left;'>[%s] %s</p>\n", timestamp, msg);
        fclose(f);
    }
}

void load_chat(char *chat_buffer, size_t size) {
    FILE *f = fopen(CHAT_FILE, "r");
    if (f) {
        fread(chat_buffer, 1, size - 1, f);
        fclose(f);
    } else {
        strcpy(chat_buffer, "<p>Nenhuma mensagem ainda.</p>");
    }
}

int main() {
    int sockfd, newsock;
    struct sockaddr_in addr;
    char buffer[4096], chat[2048] = "";

    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd < 0) { perror("socket"); return 1; }

    addr.sin_family = AF_INET;
    addr.sin_port = htons(PORT);
    addr.sin_addr.s_addr = INADDR_ANY;

    if (bind(sockfd, (struct sockaddr*)&addr, sizeof(addr)) < 0) { perror("bind"); return 1; }
    listen(sockfd, 1);
    printf("Servidor HTTP com chat rodando na porta %d...\n", PORT);

    while (1) {
        socklen_t len = sizeof(addr);
        newsock = accept(sockfd, (struct sockaddr*)&addr, &len);
        if (newsock >= 0) {
            memset(buffer, 0, sizeof(buffer));
            read(newsock, buffer, sizeof(buffer)-1);

            if (strncmp(buffer, "POST", 4) == 0) {
                char *msg_start = strstr(buffer, "msg=");
                if (msg_start) {
                    msg_start += 4;
                    char raw_msg[256], decoded[256];
                    snprintf(raw_msg, sizeof(raw_msg), "%s", msg_start);
                    url_decode(raw_msg, decoded);
                    append_message(decoded);
                }

                const char *redirect =
                    "HTTP/1.0 302 Found\r\n"
                    "Location: /\r\n\r\n";
                write(newsock, redirect, strlen(redirect));
                close(newsock);
                continue;
            }

            load_chat(chat, sizeof(chat));

            char response[8192];
            snprintf(response, sizeof(response),
                "HTTP/1.0 200 OK\r\n"
                "Content-Type: text/html\r\n\r\n"
                "<!DOCTYPE html><html lang='pt-br'><head><meta charset='UTF-8'>"
                "<title>Dreamcast - A Última Lenda da Sega</title>"
                "<style>"
                "body { background: linear-gradient(135deg, #002244, #0055aa); color: white; font-family: 'Segoe UI', sans-serif; text-align: center; margin: 0; padding: 0; }"
                "header { background-color: rgba(0,0,0,0.4); padding: 20px; }"
                "h1 { font-size: 2.5em; color: #ff6600; margin-bottom: 10px; }"
                "p { width: 80%%; margin: 10px auto; line-height: 1.6em; font-size: 1.1em; }"
                ".highlight { color: #00ccff; font-weight: bold; }"
                ".logo { margin-top: 20px; }"
                "footer { margin-top: 40px; font-size: 0.9em; opacity: 0.7; }"
                ".container { background-color: rgba(255,255,255,0.1); border-radius: 20px; padding: 20px; margin: 30px auto; width: 85%%; max-width: 800px; box-shadow: 0 0 20px rgba(0,0,0,0.5); }"
                "form { margin-top: 30px; } input { padding: 10px; width: 70%%; border-radius: 10px; border: none; }"
                "</style>"
                "<script>"
                "function setNick() {"
                "  const nick = prompt('Escolha um apelido:');"
                "  if (nick) document.cookie = 'nick=' + encodeURIComponent(nick);"
                "}"
                "function getNick() {"
                "  const match = document.cookie.match(/(^|;)\\s*nick=([^;]+)/);"
                "  return match ? decodeURIComponent(match[2]) : 'Anon';"
                "}"
                "function prepareForm() {"
                "  const nick = getNick();"
                "  const form = document.getElementById('chatForm');"
                "  form.onsubmit = function() {"
                "    const msgInput = document.getElementById('msg');"
                "    msgInput.value = '<b>' + nick + '</b>: ' + msgInput.value;"
                "  };"
                "}"
                "window.onload = function() {"
                "  if (!document.cookie.includes('nick=')) setNick();"
                "  prepareForm();"
                "};"
                "</script>"
                "</head><body>"
                "<header><h1>SEGA Dreamcast</h1><h3>A Última Lenda da Sega (1998 - 2001)</h3></header>"
                "<div class='container'>"
                "<p>O <span class='highlight'>Dreamcast</span> foi lançado pela Sega em 1998 no Japão e em 1999 no restante do mundo. "
                "Foi o primeiro console da sexta geração, muito à frente de seu tempo — trazendo suporte a <b>internet via modem</b>, "
                "<b>jogos online</b>, e até mesmo <b>navegação na web</b>.</p>"
                "<p>Com jogos icônicos como <b>Sonic Adventure</b>, <b>Shenmue</b>, <b>Jet Set Radio</b> e <b>Phantasy Star Online</b>, "
                "o Dreamcast mostrou a ousadia e a criatividade que marcaram a Sega.</p>"
                "<p>Apesar de sua vida curta, o Dreamcast deixou um legado duradouro e é lembrado até hoje como um símbolo da inovação "
                "e da paixão dos fãs. Muitos ainda mantêm viva a chama do console através de <span class='highlight'>homebrews</span> e "
                "servidores revividos pela comunidade.</p>"
                "<div class='logo'><svg width='120' height='120' viewBox='0 0 100 100'>"
                "<path fill='none' stroke='#ff6600' stroke-width='5' d='M50,50 m-30,0 a30,30 0 1,1 60,0 a30,30 0 1,1 -60,0'/>"
                "<path fill='none' stroke='#ff6600' stroke-width='3' d='M50,50 m-15,0 a15,15 0 1,1 30,0 a15,15 0 1,1 -30,0'/>"
                "</svg></div>"
                "<form method='POST' id='chatForm'>"
                "<input name='msg' id='msg' placeholder='Digite sua mensagem'/>"
                "<input type='submit' value='Enviar'/>"
                "</form>"
                "<form method=\"GET\"><button type=\"submit\">🔄 Atualizar</button></form>"
                "<hr><div>%s</div>"
                "<footer><p>Servidor hospedado diretamente no seu <span class='highlight'>SEGA Dreamcast</span></p>"
                "<p>&copy; 1998–2025 — Dreamcast Forever</p></footer></div></body></html>", chat);

            write(newsock, response, strlen(response));
            close(newsock);
            printf("Requisicao atendida de %s\n", inet_ntoa(addr.sin_addr));
        }
    }

    close(sockfd);
    return 0;
}
