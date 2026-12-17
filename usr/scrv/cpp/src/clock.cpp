#include <cstdio>
#include <ctime>
#include <unistd.h>
#include <cstring>
#include <cstdlib>
#include <termios.h>
#include <fcntl.h>

#define RESET   "\033[0m"
#define CYAN    "\033[36m"
#define GREEN   "\033[32m"
#define YELLOW  "\033[33m"
#define BOLD    "\033[1m"
#define CLEAR   "\033[2J\033[H"

const char* meses[] = {
  "Janeiro", "Fevereiro", "Marco", "Abril", "Maio", "Junho",
  "Julho", "Agosto", "Setembro", "Outubro", "Novembro", "Dezembro"
};

const char* estacao_do_ano(int mes, int dia) {
  if ((mes == 12 && dia >= 21) || (mes <= 2) || (mes == 3 && dia < 20)) return "Verao";
  if ((mes == 3 && dia >= 20) || (mes <= 5) || (mes == 6 && dia < 21)) return "Outono";
  if ((mes == 6 && dia >= 21) || (mes <= 8) || (mes == 9 && dia < 23)) return "Inverno";
  return "Primavera";
}

void print_data_grande(int dia, int mes, int ano) {
  char data[100];
  std::sprintf(data, "%02d de %s de %d", dia, meses[mes], ano);

  for (int i = 0; i < 3; ++i) std::printf("\n");
  for (int i = 0; i < 15; ++i) std::printf(" ");
  std::printf(YELLOW BOLD "=== %s ===\n\n" RESET, data);
}

void print_relogio_grande(int h, int m, int s) {
  char buffer[9];
  std::sprintf(buffer, "%02d:%02d:%02d", h, m, s);

  const char* digitos[] = {
    " __  \n|  | \n|__| ", // 0
    "     \n  |  \n  |  ", // 1
    " __  \n __| \n|__  ", // 2
    " __  \n __| \n __| ", // 3
    "     \n|__| \n   | ", // 4
    " __  \n|__  \n __| ", // 5
    " __  \n|__  \n|__| ", // 6
    " __  \n   | \n   | ", // 7
    " __  \n|__| \n|__| ", // 8
    " __  \n|__| \n __| ", // 9
    "     \n  o  \n  o  "  // :
  };

  for (int linha = 0; linha < 3; ++linha) {
    for (int i = 0; i < 10; ++i) std::printf(" ");
    for (int i = 0; i < 8; ++i) {
      char c = buffer[i];
      const char* d = (c == ':') ? digitos[10] : digitos[c - '0'];
      const char* linha_ptr = d;
      for (int l = 0; l < linha; ++l) {
        linha_ptr = strchr(linha_ptr, '\n') + 1;
      }
      while (*linha_ptr && *linha_ptr != '\n') {
        std::printf(BOLD GREEN "%c" RESET, *linha_ptr++);
      }
      std::printf(" ");
    }
    std::printf("\n");
  }
}

void print_timezone() {
  char buffer[256];
  ssize_t len = readlink("/etc/localtime", buffer, sizeof(buffer) - 1);
  if (len != -1) {
    buffer[len] = '\0';
    const char* zona = strstr(buffer, "zoneinfo/");
    if (zona) {
      zona += 9; // pula "zoneinfo/"
      std::printf(CYAN "Fuso: %s\n" RESET, zona);
      return;
    }
  }
  std::printf(CYAN "Fuso: (desconhecido)\n" RESET);
}

void configurar_terminal() {
  system("setterm -blank 0 -powersave off -powerdown 0 -cursor off"); // Scrivani: nao apagar tela, não piscar cursor
  termios config;
  tcgetattr(0, &config);
  config.c_lflag &= ~(ICANON | ECHO); // modo raw
  tcsetattr(0, TCSANOW, &config);
  fcntl(0, F_SETFL, O_NONBLOCK); // leitura não bloqueante
}

void restaurar_terminal() {
  system("setterm -cursor on"); // Scrivani: restaura cursor on
  termios config;
  tcgetattr(0, &config);
  config.c_lflag |= (ICANON | ECHO);
  tcsetattr(0, TCSANOW, &config);
}


int main() {
  configurar_terminal();
  while (true) {
    time_t t = time(NULL);
    struct tm* now = localtime(&t);

    int dia = now->tm_mday;
    int mes = now->tm_mon;
    int ano = now->tm_year + 1900;

    const char* estacao = estacao_do_ano(mes, dia);

    std::printf(CLEAR);
    for (int i = 0; i < 5; ++i) std::printf("\n");
	
    std::printf(CYAN "Estacao: %s\n" RESET, estacao);
    print_timezone();
    print_data_grande(dia, mes, ano);
    print_relogio_grande(now->tm_hour, now->tm_min, now->tm_sec);

	sleep(1);

	char tecla = getchar();
    if (tecla == '\n') break;
	if (tecla == 27) break;
  }
  restaurar_terminal();
  return 0;
}
