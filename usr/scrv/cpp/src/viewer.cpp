#include <cstdio>
#include <cstring>

#define RESET   "\033[0m"
#define GREEN   "\033[32m"
#define RED     "\033[31m"
#define CYAN    "\033[36m"
#define BOLD    "\033[1m"

int main() {
  char nome[100], linha[256];

  std::printf(CYAN BOLD "Digite o nome do arquivo: " RESET);
  std::scanf("%s", nome);

  FILE* f = std::fopen(nome, "r");
  if (!f) {
    std::printf(RED BOLD "Arquivo nao encontrado.\n" RESET);
    return 1;
  }

  std::printf(GREEN "\n--- Conteudo de %s ---\n\n" RESET, nome);

  while (std::fgets(linha, sizeof(linha), f)) {
    std::printf("%s", linha);  // mantem a cor padrao do terminal para o conteudo
  }

  std::fclose(f);
  std::printf(GREEN "\n--- Fim do arquivo ---\n" RESET);
  return 0;
}
