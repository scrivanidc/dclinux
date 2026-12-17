#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <cstring>
#include <unistd.h>
#include <sys/time.h>

// ---------------------- CORES ANSI -------------------------
#define RESET   "\033[0m"
#define GREEN   "\033[32m"
#define RED     "\033[31m"
#define CYAN    "\033[36m"
#define YELLOW  "\033[33m"
#define MAGENTA "\033[35m"
#define BOLD    "\033[1m"

// ---------------------- VARIÁVEIS GLOBAIS -------------------
bool portugues = false;
bool usar_emojis = false;

// ---------------------- FUNÇÕES AUXILIARES ------------------

bool suporta_emojis() {
    const char* tty = ttyname(0);
    if (!tty) return false;
    return std::strstr(tty, "pts") != NULL;
}

void escape_url(const char* input, char* output, size_t max_len) {
    size_t j = 0;
    for (size_t i = 0; input[i] != '\0' && j < max_len - 1; ++i) {
        if (input[i] == ' ') {
            if (j + 3 >= max_len - 1) break;
            output[j++] = '%'; output[j++] = '2'; output[j++] = '0';
        } else if (input[i] == '|') {
            if (j + 3 >= max_len - 1) break;
            output[j++] = '%'; output[j++] = '7'; output[j++] = 'C';
        } else {
            output[j++] = input[i];
        }
    }
    output[j] = '\0';
}

// ---------------------- RANKINGS ---------------------------

void carregar_ranking_global() {
    std::system(portugues ? "./ranking_global.sh pt" : "./ranking_global.sh en");

    FILE* g = std::fopen("/root/ranking_global.txt", "r");
    if (!g) return;

    if (portugues)
        std::printf(YELLOW BOLD "\n------------------ Ranking Global de Jogadores -----------------------------\n" RESET);
    else
        std::printf(YELLOW BOLD "\n------------------ Global Players Ranking ----------------------------------\n" RESET);

    char linha[256];
    while (std::fgets(linha, sizeof(linha), g))
        std::printf("%s", linha);

    std::fclose(g);
    std::printf(YELLOW BOLD "----------------------------------------------------------------------------\n" RESET);
}

void mostrar_ranking_local() {
    FILE* f = std::fopen("/root/ranking_local.txt", "r");
    if (!f) return;

    if (portugues)
        std::printf(YELLOW BOLD "\n------------------ Ranking Local de Jogadores ------------------------------\n" RESET);
    else
        std::printf(YELLOW BOLD "\n------------------ Local Players Ranking -----------------------------------\n" RESET);

    char linha[256];
    while (std::fgets(linha, sizeof(linha), f))
        std::printf("%s", linha);

    std::fclose(f);
    std::printf(YELLOW BOLD "----------------------------------------------------------------------------\n" RESET);
}

// ---------------------- NOME DO JOGADOR ---------------------

void perguntar_nome(char* nome) {
    if (portugues)
        std::printf(YELLOW "Digite seu nome: " RESET);
    else
        std::printf(YELLOW "Enter your name: " RESET);

    std::fgets(nome, 100, stdin);
    nome[strcspn(nome, "\n")] = 0;

    char* p = nome;
    while (*p == ' ') p++;

    if (*p == '\0')
        std::strcpy(nome, portugues ? "Anonimo" : "Anonymous");
}

// ---------------------- DIFICULDADE -------------------------

int escolher_dificuldade(int& limite, const char*& modo) {
    char entrada[16];

    if (portugues) {
        std::printf(YELLOW "\nEscolha a dificuldade:\n" RESET);
        std::printf("1 - Normal (0 – 100)\n2 - Hard (0 – 200)\n3 - Very Hard (0 – 300)\n");
        std::printf("Digite o numero da opcao: ");
    } else {
        std::printf(YELLOW "\nChoose difficulty:\n" RESET);
        std::printf("1 - Normal (0 – 100)\n2 - Hard (0 – 200)\n3 - Very Hard (0 – 300)\n");
        std::printf("Enter option number: ");
    }

    std::fgets(entrada, sizeof(entrada), stdin);
    entrada[strcspn(entrada, "\n")] = 0;

    int opcao;
    if (std::sscanf(entrada, "%d", &opcao) != 1) opcao = 1;

    switch (opcao) {
        default: 
        case 1: limite = 100; modo = "normal"; break;
        case 2: limite = 200; modo = "hard"; break;
        case 3: limite = 300; modo = "very-hard"; break;
    }

    return opcao;
}

// ---------------------- ENVIO DO RANKING --------------------

void enviar_ranking_global(const char* modo) {
    char resposta[10];

    if (portugues)
        std::printf(YELLOW "\nDeseja enviar seus dados para o ranking global? (s/n): " RESET);
    else
        std::printf(YELLOW "\nDo you wish to submit your data for the global ranking? (y/n): " RESET);

    std::fgets(resposta, sizeof(resposta), stdin);
    resposta[strcspn(resposta, "\n")] = 0;

    if (!(resposta[0] == 's' || resposta[0] == 'S' ||
          resposta[0] == 'y' || resposta[0] == 'Y')) {
        if (portugues)
            std::printf(CYAN "Dados mantidos localmente.\n" RESET);
        else
            std::printf(CYAN "Data stored locally.\n" RESET);
        return;
    }

    if (portugues)
        std::printf(YELLOW "Enviando dados ao servidor...\n" RESET);
    else
        std::printf(YELLOW "Uploading data to server...\n" RESET);

    FILE* envio = std::fopen("/root/ranking_local.csv", "r");
    FILE* enviados = std::fopen("/root/ranking_enviado.csv", "a+");

    if (!envio || !enviados) {
        std::printf(RED "Erro ao abrir arquivos de envio.\n" RESET);
        return;
    }

    char linha[256], linha2[256];
    while (std::fgets(linha, sizeof(linha), envio)) {
        bool ja = false;

        rewind(enviados);
        while (std::fgets(linha2, sizeof(linha2), enviados)) {
            if (strcmp(linha, linha2) == 0) { ja = true; break; }
        }

        if (!ja) {
            char nick[100], pais[10] = "XX";
            int tent;
            double tempo;

            FILE* geo = popen("carl -s https://ipinfo.io/country", "r");
            if (geo) { fgets(pais, 10, geo); pais[strcspn(pais, "\n")] = 0; pclose(geo); }

            if (std::sscanf(linha, "%99[^,],%d,%lf", nick, &tent, &tempo) == 3) {
                char nickOK[300];
                escape_url(nick, nickOK, 300);

                char cmd[600];
                snprintf(cmd, sizeof(cmd),
                    "carl \"https://script.google.com/macros/s/AKfycbytbc1-Qu9mYD2FXkuVZyfeGQnhuiOq90i9RciVAFSDE_NFWCuWOgyJuu8YraXa5WD-NQ/exec?nome=%s&tempo=%.3f&tentativas=%d&pais=%s&modo=%s\" > /dev/null 2>&1",
                    nickOK, tempo, tent, pais, modo);

                system(cmd);
                fputs(linha, enviados);
            }
        }
    }

    fclose(envio);
    fclose(enviados);

    if (portugues)
        std::printf(GREEN "Dados enviados com sucesso!\n" RESET);
    else
        std::printf(GREEN "Upload complete!\n" RESET);
}

// ---------------------- RODADA DO JOGO ----------------------

void jogar_rodada() {
    char nome[100];

    perguntar_nome(nome);

    int limite;
    const char* modo;
    escolher_dificuldade(limite, modo);

    int segredo = rand() % (limite + 1);
    int tentativas = 0;
    int palpite;

    if (portugues) {
        std::printf(CYAN "\nOla, %s! Tente adivinhar entre 1 e %d.\n" RESET, nome, limite);
        std::printf(YELLOW "Aperte Enter para iniciar.\n" RESET);
    } else {
        std::printf(CYAN "\nHi, %s! Guess between 1 and %d.\n" RESET, nome, limite);
        std::printf(YELLOW "Press Enter to start.\n" RESET);
    }

    char lixo[32];
    fgets(lixo, sizeof(lixo), stdin);

    struct timeval inicio, fim;
    gettimeofday(&inicio, NULL);

    char entrada[32];

    while (true) {

        // entrada válida
        while (true) {
            if (portugues)
                printf(CYAN BOLD "\nSeu palpite: " RESET);
            else
                printf(CYAN BOLD "\nYour guess: " RESET);

            fgets(entrada, sizeof(entrada), stdin);
            entrada[strcspn(entrada, "\n")] = 0;

            if (sscanf(entrada, "%d", &palpite) == 1) {
                tentativas++;
                break;
            } else {
                if (portugues) printf(RED "Insira numeros validos.\n" RESET);
                else printf(RED "Enter valid numbers.\n" RESET);
            }
        }

        if (palpite == segredo) break;

        int dist = abs(palpite - segredo);
        double p = dist / (double) limite;

        const char* dir = (palpite < segredo)
                              ? (portugues ? "mais acima" : "higher")
                              : (portugues ? "mais abaixo" : "lower");

        const char* emoji =
            p >= 0.5  ? (usar_emojis ? "❄️ " : "") :
            p >= 0.3  ? (usar_emojis ? "🥶 " : "") :
            p >= 0.15 ? (usar_emojis ? "🌡️ " : "") :
            p >= 0.05 ? (usar_emojis ? "🔥 " : "") :
                        (usar_emojis ? "♨️ " : "");

        if (p >= 0.5)
            printf(CYAN "%s%s!\n" RESET, emoji, portugues ? "Frio demais" : "Too cold");
        else if (p >= 0.3)
            printf(GREEN "%s%s!\n" RESET, emoji, portugues ? "Ainda longe" : "Still far");
        else if (p >= 0.15)
            printf(YELLOW "%s%s!\n" RESET, emoji, portugues ? "Esquentando" : "Getting hotter");
        else if (p >= 0.05)
            printf(MAGENTA "%s%s!\n" RESET, emoji, portugues ? "Quente!" : "Hot!");
        else
            printf(RED "%s%s!\n" RESET, emoji, portugues ? "Muito quente!" : "Boiling!");

        printf("(%s)\n", dir);
    }

    // acerto
    gettimeofday(&fim, NULL);
    long s = fim.tv_sec - inicio.tv_sec;
    long ms = (fim.tv_usec - inicio.tv_usec) / 1000;
    if (ms < 0) { s--; ms += 1000; }

    double dur = s + ms / 1000.0;

    if (usar_emojis)
        printf(GREEN BOLD "\n%s %s! %d 🎉\n" RESET,
               portugues ? "Parabens" : "Congratulations",
               nome, segredo);
    else
        printf(GREEN BOLD "\n%s %s! %d\n" RESET,
               portugues ? "Parabens" : "Congratulations",
               nome, segredo);

    printf(YELLOW "%s %.3f | %s %d\n" RESET,
           portugues ? "Tempo:" : "Time:",
           dur,
           portugues ? "Tentativas:" : "Shots:",
           tentativas);

    // salva ranking local
    FILE* f = fopen("/root/ranking_local.txt", "a");
    if (f) {
        fprintf(f, "%-20s | %.5fs | %d | %s\n",
                nome, dur, tentativas, modo);
        fclose(f);
    }

    FILE* csv = fopen("/root/ranking_local.csv", "a");
    if (csv) {
        fprintf(csv, "%s,%d,%.3f,%s\n", nome, tentativas, dur, modo);
        fclose(csv);
    }

    mostrar_ranking_local();
    enviar_ranking_global(modo);
}

// ---------------------- LOOP PRINCIPAL ----------------------

void loop_principal() {
    while (true) {
        carregar_ranking_global();
        mostrar_ranking_local();

        jogar_rodada();

        char resp[10];
        if (portugues)
            printf(YELLOW "\nDeseja jogar novamente? (s/n): " RESET);
        else
            printf(YELLOW "\nPlay again? (y/n): " RESET);

        fgets(resp, sizeof(resp), stdin);
        resp[strcspn(resp, "\n")] = 0;

        if (!(resp[0] == 's' || resp[0] == 'S' ||
              resp[0] == 'y' || resp[0] == 'Y'))
            break;
    }
}

// ---------------------- MAIN -------------------------------

int main() {
    srand(time(NULL));
    usar_emojis = suporta_emojis();

    // pergunta idioma
    char idioma_raw[10];
    printf(YELLOW "Escolha o idioma / Choose language (pt/en): " RESET);
    fgets(idioma_raw, sizeof(idioma_raw), stdin);
    idioma_raw[strcspn(idioma_raw, "\n")] = 0;

    char* id = idioma_raw;
    while (*id == ' ') id++;

    portugues = (strcmp(id, "pt") == 0 || strcmp(id, "PT") == 0);

    // entra no ciclo do jogo
    loop_principal();

    if (portugues)
        printf(CYAN BOLD "\nObrigado por jogar!\n" RESET);
        printf(CYAN BOLD "\nRanking completo em bit.ly/adivinhe_linuxdc\n" RESET);
        printf(CYAN BOLD "'Adivinhe Rapido LinuxDC' - desenvolvido por Scrivani\n" RESET);
    else
        printf(CYAN BOLD "\nThank you for playing!\n" RESET);
        printf(CYAN BOLD "'Complete ranking: bit.ly/adivinhe_linuxdc\n" RESET, nome);
        printf(CYAN BOLD "'Adivinhe Rapido LinuxDC' - developed by Scrivani\n" RESET, nome);

    return 0;
}
