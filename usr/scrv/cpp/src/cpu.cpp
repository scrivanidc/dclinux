#include <cstdio>
#include <cstdlib>
#include <unistd.h>

void lerCPU(unsigned long& user, unsigned long& nice, unsigned long& system, unsigned long& idle) {
  FILE* f = std::fopen("/proc/stat", "r");
  if (!f) {
    std::printf("\033[1;31mErro: Não foi possível ler /proc/stat\033[0m\n");
    std::exit(1);
  }

  char label[10];
  std::fscanf(f, "%s %lu %lu %lu %lu", label, &user, &nice, &system, &idle);
  std::fclose(f);
}

int main() {
  std::printf("\033[1;36m🖥️ Monitor de CPU - Scrivani Builds (Tempo Real)\033[0m\n");

  while (true) {
    unsigned long user1, nice1, system1, idle1;
    unsigned long user2, nice2, system2, idle2;

    lerCPU(user1, nice1, system1, idle1);
    sleep(1);
    lerCPU(user2, nice2, system2, idle2);

    unsigned long total1 = user1 + nice1 + system1 + idle1;
    unsigned long total2 = user2 + nice2 + system2 + idle2;

    unsigned long total_diff = total2 - total1;
    unsigned long idle_diff = idle2 - idle1;

    double uso_cpu = 100.0 * (total_diff - idle_diff) / total_diff;

    std::printf("\033[2J\033[H"); // limpa a tela
    std::printf("\033[1;32mUso atual da CPU:\033[0m \033[1;33m%.2f%%\033[0m\n", uso_cpu);
    std::printf("\033[1;34muser=%lu system=%lu idle=%lu\033[0m\n", user2, system2, idle2);
    std::printf("\033[1;36mAtualizando a cada 1 segundo... Pressione Ctrl+C para sair.\033[0m\n");
  }

  return 0;
}
