#include <cstdio>
#include <cstdlib>
#include <unistd.h>

void animarTexto(const char* texto, int delay_ms = 50) {
  for (int i = 0; texto[i] != '\0'; ++i) {
    std::printf("\033[1;35m%c\033[0m", texto[i]);
    std::fflush(stdout);
    usleep(delay_ms * 1000);
  }
  std::puts("");
}

int main() {
  std::system("clear");
  std::puts("\033[1;36m=========================================\033[0m");
  std::puts("\033[1;33m🚀 Bem-vindo ao Super Hello World!\033[0m");
  std::puts("\033[1;36m=========================================\033[0m\n");

  animarTexto("Olá, Dreamcast! 👾");

  std::puts("\n\033[1;32mSeu terminal está vivo e pulsando energia!\033[0m");
  std::puts("\033[1;34mPowered by Scrivani Builds 💻\033[0m");

  return 0;
}
