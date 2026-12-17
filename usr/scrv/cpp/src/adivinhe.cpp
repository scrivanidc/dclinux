#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <cstring>
#include <unistd.h>
#include <sys/time.h>

#define RESET   "\033[0m"
#define GREEN   "\033[32m"
#define RED     "\033[31m"
#define CYAN    "\033[36m"
#define YELLOW  "\033[33m"
#define MAGENTA "\033[35m"
#define BOLD    "\033[1m"

bool portugues = false;

bool suporta_emojis() {
  const char* tty = ttyname(0);
  if (!tty) return false;
  return std::strstr(tty, "pts") != NULL;
}

void mostrar_ranking() {
  FILE* f = std::fopen("/root/ranking_local.txt", "r");
  if (f) {
    if (portugues)
      std::printf(YELLOW BOLD "\n------------------ Ranking Local de Jogadores ------------------------------\n" RESET);
    else
      std::printf(YELLOW BOLD "\n------------------ Local Players Ranking -----------------------------------\n" RESET);
	char linha[256];
    while (std::fgets(linha, sizeof(linha), f)) {
      std::printf("%s", linha);
    }
    std::fclose(f);
    std::printf(YELLOW BOLD "----------------------------------------------------------------------------\n" RESET);
  }
}

void escape_url(const char* input, char* output, size_t max_len) {
  size_t j = 0;
  for (size_t i = 0; input[i] != '\0' && j < max_len - 1; ++i) {
    if (input[i] == ' ') {
      if (j + 3 >= max_len - 1) break;
      output[j++] = '%';
      output[j++] = '2';
      output[j++] = '0';
    } else if (input[i] == '|') {
      if (j + 3 >= max_len - 1) break;
      output[j++] = '%';
      output[j++] = '7';
      output[j++] = 'C';
    } else {
      output[j++] = input[i];
    }
  }
  output[j] = '\0';
}

int main() {
  char nome[100];
  int palpite, tentativas = 0;
  std::srand(std::time(NULL));
  bool usar_emojis = suporta_emojis();
  
  char idioma_raw[10];
  std::printf(YELLOW "Escolha o idioma / Choose language (pt/en): " RESET);
  std::fgets(idioma_raw, sizeof(idioma_raw), stdin);
  idioma_raw[strcspn(idioma_raw, "\n")] = 0; // remove o \n
  
  // Remove espaços a esquerda
  char* idioma = idioma_raw;
  while (*idioma == ' ') idioma++;
  
  // Se vazio ou invalido, define como "en"
  if (*idioma == '\0' || (std::strcmp(idioma, "pt") != 0 && std::strcmp(idioma, "PT") != 0)) {
    idioma = (char*)"en";
  } else {
      idioma = (char*)"pt";
  }
  
  portugues = (std::strcmp(idioma, "pt") == 0);

  std::system(portugues ? "./ranking_global.sh pt" : "./ranking_global.sh en");
  
  FILE* g = std::fopen("/root/ranking_global.txt", "r");
  if (g) {
    if (portugues)
      std::printf(YELLOW BOLD "\n------------------ Ranking Global de Jogadores -----------------------------\n" RESET);
    else
      std::printf(YELLOW BOLD "\n------------------ Global Players Ranking ----------------------------------\n" RESET);
  
    char linha[256];
    while (std::fgets(linha, sizeof(linha), g)) {
      std::printf("%s", linha);
    }
    std::fclose(g);
    std::printf(YELLOW BOLD "----------------------------------------------------------------------------\n" RESET);
  }

  mostrar_ranking();

  std::printf(CYAN BOLD "\n+-----------------------------------------------+\n");
  
  if (portugues)
    std::printf("| Bem-vindo ao Jogo 'Adivinhe Rapido LinuxDC'  |\n");
  else
	std::printf("| Welcome to the game 'Adivinhe Rapido LinuxDC' |\n");  
  std::printf("+-----------------------------------------------+\n" RESET);
  if (portugues)
    std::printf(YELLOW "Digite seu nome: " RESET);
  else
	std::printf(YELLOW "Enter your name: " RESET);
  
  std::fgets(nome, sizeof(nome), stdin);
  nome[strcspn(nome, "\n")] = 0; // remove o \n
  
  // Remove espaços a esquerda
  char* p = nome;
  while (*p == ' ') p++;
  
  // Se estiver vazio apos remover espacos, define como 'Anonimo'
  if (*p == '\0') {
    std::strcpy(nome, "Anonimo");
  }

  char entrada_dificuldade[16];  
  int dificuldade = 1;
  int limite = 100;
  const char* modo = "normal";

  if (portugues) {
    std::printf(YELLOW "\nEscolha a dificuldade:\n" RESET);
    std::printf("1 - Normal (0–100)\n2 - Hard (0–200)\n3 - Very Hard (0–300)\n");
    std::printf("Digite o numero da opcao: ");
  } else {
    std::printf(YELLOW "\nChoose difficulty:\n" RESET);
    std::printf("1 - Normal (0–100)\n2 - Hard (0–200)\n3 - Very Hard (0–300)\n");
    std::printf("Enter option number: ");
  }

  std::fgets(entrada_dificuldade, sizeof(entrada_dificuldade), stdin);
  entrada_dificuldade[strcspn(entrada_dificuldade, "\n")] = 0; // remove \n

  int opcao;
  if (std::sscanf(entrada_dificuldade, "%d", &opcao) == 1) {
    switch (opcao) {
      case 2: dificuldade = 2; limite = 200; modo = "hard"; break;
      case 3: dificuldade = 3; limite = 300; modo = "very-hard"; break;
      default: dificuldade = 1; limite = 100; modo = "normal"; break;
    }
  }
  
  int segredo = std::rand() % (limite + 1);

  if (portugues) {
    std::printf(CYAN "\nOla, " RESET "%s" CYAN "! Tente adivinhar o numero entre 1 e %d.\n" RESET, nome, limite);
    std::printf(YELLOW "Quanto mais perto, mais quente! Boa sorte!\n" RESET); 
    std::printf(YELLOW "Aperte Enter para iniciar:\n" RESET); 
  } else {
    std::printf(CYAN "\nHi, " RESET "%s" CYAN "! Try to guess the number between 1 and %d.\n" RESET, nome, limite);	
    std::printf(YELLOW "The closer you get, the hotter it gets! Good luck!\n" RESET);
    std::printf(YELLOW "Press Enter to start: " RESET);
  }
  
  char comecou[32];
  std::fgets(comecou, sizeof(comecou), stdin);

  struct timeval inicio, fim;
  gettimeofday(&inicio, NULL);
  char entrada[32];

  while (true) {
    
    while (true) {
      if (portugues)
        std::printf(CYAN BOLD "\nSeu palpite: " RESET);
      else
        std::printf(CYAN BOLD "\nYour guess: " RESET);
    
      std::fgets(entrada, sizeof(entrada), stdin);
      entrada[strcspn(entrada, "\n")] = 0; // remove \n
    
      if (std::sscanf(entrada, "%d", &palpite) == 1) {
        tentativas++;
        break; // entrada valida, sai do loop
      } else {
        if (portugues)
          std::printf(RED "Entrada invalida. Digite apenas nameros inteiros.\n" RESET);
        else
          std::printf(RED "Invalid input. Please enter integer numbers only.\n" RESET);
      }
    }

    if (palpite == segredo) {
	  
	  gettimeofday(&fim, NULL);
      long segundos = fim.tv_sec - inicio.tv_sec;
      long milissegundos = (fim.tv_usec - inicio.tv_usec) / 1000;
      if (milissegundos < 0) {
        segundos -= 1;
        milissegundos += 1000;
      }
	  double duracao = segundos + (milissegundos / 1000.0);

      if (usar_emojis)
        if (portugues)
          std::printf(GREEN BOLD "\nParabens %s! Voce acertou o numero %d. 🎉\n" RESET, nome, segredo);
        else
          std::printf(GREEN BOLD "\nCongratulations %s! You got the number right: %d. 🎉\n" RESET, nome, segredo);
      else
        if (portugues)
          std::printf(GREEN BOLD "\nParabens %s! Voce acertou o numero %d.\n" RESET, nome, segredo);
        else
          std::printf(GREEN BOLD "\nCongratulations %s! You got the number right: %d.\n" RESET, nome, segredo);

      if (portugues)
        std::printf(YELLOW "Tempo total: %.3f segundos | Tentativas: %d\n" RESET, duracao, tentativas);
      else
        std::printf(YELLOW "Total time: %.3f seconds | Shots: %d\n" RESET, duracao, tentativas);


      FILE* f = std::fopen("/root/ranking_local.txt", "a");
      if (f) {
        if (portugues)
          std::fprintf(f, "%-20s | Tempo: %-8.3fs | Tentativas: %-2d | Modo: %s\n", nome, duracao, tentativas, modo);
        else
          std::fprintf(f, "%-20s | Time : %-8.3fs | Shots : %-6d | Mode: %s\n", nome, duracao, tentativas, modo);
        std::fclose(f);
      } else {
        std::printf(RED "Erro ao salvar ranking.\n" RESET);
      }
	  
      FILE* local = std::fopen("/root/ranking_local.csv", "a");
      if (local) {
        std::fprintf(local, "%s,%d,%.3f,%s\n", nome, tentativas, duracao, modo);
        std::fclose(local);
      }

      mostrar_ranking();

      char resposta[10];
      if (portugues)
        std::printf(YELLOW "\nDeseja enviar seus dados para o ranking global? (s/n): " RESET);
      else
        std::printf(YELLOW "\nDo you wish to submit your data for the global ranking? (y/n): " RESET);

	  std::fgets(resposta, sizeof(resposta), stdin);
      resposta[strcspn(resposta, "\n")] = 0; // remove \n
	  
      if (resposta[0] == 's' || resposta[0] == 'S' || resposta[0] == 'y' || resposta[0] == 'Y') {

        if (portugues)
          std::printf(YELLOW "Iniciando processos de envio ao servidor, por favor aguarde.\n" RESET);
        else
          std::printf(YELLOW "Initiating the upload process to the server, please wait.\n" RESET);		  

        FILE* envio = std::fopen("/root/ranking_local.csv", "r");
        FILE* enviados = std::fopen("ranking_enviado.csv", "a+"); // leitura e escrita
      
        if (envio && enviados) {
          char linha[256];
          char enviados_linha[256];
          bool ja_enviado;
      
          while (std::fgets(linha, sizeof(linha), envio)) {
            ja_enviado = false;
      
            // Verifica se a linha ja esta em ranking_enviado.csv
            rewind(enviados);
            while (std::fgets(enviados_linha, sizeof(enviados_linha), enviados)) {
              if (std::strcmp(linha, enviados_linha) == 0) {
                ja_enviado = true;
                break;
              }
            }
      
            if (!ja_enviado) {
              char nick[100];
              int tentativas;
			  double tempo;			  
              char pais[10] = "XX"; // valor padrao
              FILE* geo = popen("carl -s https://ipinfo.io/country", "r");
              if (geo) {
                fgets(pais, sizeof(pais), geo);
                pais[strcspn(pais, "\n")] = 0; // remove \n
                pclose(geo);
              }
			  
              if (std::sscanf(linha, "%99[^,],%d,%lf", nick, &tentativas, &tempo) == 3) {
                char nick_escapado[300];
                escape_url(nick, nick_escapado, sizeof(nick_escapado));
                
                char comando[512];
                std::snprintf(comando, sizeof(comando),
                  "carl \"https://script.google.com/macros/s/AKfycbytbc1-Qu9mYD2FXkuVZyfeGQnhuiOq90i9RciVAFSDE_NFWCuWOgyJuu8YraXa5WD-NQ/exec?nome=%s&tempo=%.3f&tentativas=%d&pais=%s&modo=%s\" > /dev/null 2>&1",
                  nick_escapado, tempo, tentativas, pais, modo);
                std::system(comando);
      
                // Marca como enviado
                std::fputs(linha, enviados);
              }
            }
          }
      
          std::fclose(envio);
          std::fclose(enviados);

          if (portugues)
            std::printf(GREEN "Todos os dados foram enviados com sucesso!\n" RESET);
          else
            std::printf(GREEN "All data has been sent!\n" RESET);
        } else {
          std::printf(RED "\nErro ao abrir arquivos de envio.\n" RESET);
        }
      } else if (resposta[0] == '\0') {
	    // Entrada vazia, assume que nao quer enviar
	    if (portugues)
	      std::printf(CYAN "Nenhuma opção escolhida. Seus dados foram salvos localmente. Você pode enviá-los depois.\n" RESET);
	    else
	      std::printf(CYAN "No option selected. Your data has been saved locally. You can send it later.\n" RESET);
      } else {
	    if (portugues)
          std::printf(CYAN "Seus dados foram salvos localmente. Você pode enviá-los depois.\n" RESET);
        else
          std::printf(CYAN "Your data has been saved locally. You can send it later.\n" RESET);
      }
      break;
    }

    int distancia = std::abs(palpite - segredo);
	double proporcao = distancia / (double)limite;
	const char* direcao;

    if (portugues)
      direcao = (palpite < segredo) ? "mais acima" : "mais abaixo";
    else
      direcao = (palpite < segredo) ? "higher" : "lower";

    if (portugues)
      if (proporcao >= 0.5)
        std::printf(CYAN "%sFrio demais! Tente um numero %s.\n" RESET, usar_emojis ? "❄️ " : "", direcao);
      else if (proporcao >= 0.3)
        std::printf(GREEN "%sAinda esta longe. Tente %s.\n" RESET, usar_emojis ? "🥶 " : "", direcao);
      else if (proporcao >= 0.15)
        std::printf(YELLOW "%sEsta esquentando! Tente %s.\n" RESET, usar_emojis ? "🌡️ " : "", direcao);
      else if (proporcao >= 0.05)
        std::printf(MAGENTA "%sQuente! Voce esta perto. Tente %s.\n" RESET, usar_emojis ? "🔥 " : "", direcao);
      else
        std::printf(RED "%sQuentissimo! So falta um pouco %s.\n" RESET, usar_emojis ? "♨️  " : "", direcao);
    else
      if (proporcao >= 0.5)
        std::printf(CYAN "%sToo cold! Try a %s number.\n" RESET, usar_emojis ? "❄️ " : "", direcao);
      else if (proporcao >= 0.3)
        std::printf(GREEN "%sIt's still far away. Try going %s.\n" RESET, usar_emojis ? "🥶 " : "", direcao);
      else if (proporcao >= 0.15)
        std::printf(YELLOW "%sIt's getting hotter! Try %s.\n" RESET, usar_emojis ? "🌡️ " : "", direcao);
      else if (proporcao >= 0.05)
        std::printf(MAGENTA "%sHot! You're close. Try %s.\n" RESET, usar_emojis ? "🔥 " : "", direcao);
      else
        std::printf(RED "%sHot as can be! Just a little more to go: %s.\n" RESET, usar_emojis ? "♨️  " : "", direcao);
  }

  if (portugues) {
    std::printf(CYAN BOLD "\nObrigado por jogar, %s!\n" RESET, nome);
    std::printf(CYAN BOLD "Adivinhe para Linux DC - desenvolvido por Scrivani\n" RESET, nome);
  } else {
    std::printf(CYAN BOLD "\nThank you for playing, %s!\n" RESET, nome);
    std::printf(CYAN BOLD "'Adivinhe Rapido LinuxDC' - developed by Scrivani\n" RESET, nome);
  }	
  return 0;
}
