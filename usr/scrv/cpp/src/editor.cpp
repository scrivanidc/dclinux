#include <cstdio>
#include <cstring>

#define RESET   "\033[0m"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"
#define BOLD    "\033[1m"

int main() {
  char nome[100], linha[256];
  std::printf(CYAN BOLD "=== Editor de Texto ===\n" RESET);
  std::printf(YELLOW "Digite o nome do arquivo: " RESET);
  std::scanf("%s", nome);
  getchar(); // limpa o \n pendente

  FILE* f = std::fopen(nome, "r");
  if (f != NULL) {
    std::printf(GREEN "\nConteudo atual de '%s':\n" RESET, nome);
    while (std::fgets(linha, sizeof(linha), f))
      std::fputs(linha, stdout);
    std::fclose(f);
  } else {
    std::printf(RED "\nArquivo nao existe. Sera criado.\n" RESET);
  }

  std::printf(YELLOW "\nEscolha o modo de edicao:\n" RESET);
  std::puts("1) Sobrescrever");
  std::puts("2) Adicionar ao final");
  std::printf(YELLOW "Opção: " RESET);
  int modo;
  std::scanf("%d", &modo);
  getchar(); // limpa o \n pendente

  const char* modo_abertura = (modo == 2) ? "a" : "w";
  f = std::fopen(nome, modo_abertura);
  if (f == NULL) {
    std::printf(RED "Erro ao abrir arquivo para escrita.\n" RESET);
    return 1;
  }

  std::printf(CYAN "\nDigite o conteúdo (digite 'FIM' para encerrar):\n" RESET);
  while (true) {
    std::fgets(linha, sizeof(linha), stdin);
    if (std::strncmp(linha, "FIM", 3) == 0) break;
    std::fputs(linha, f);
  }

  std::fclose(f);
  std::printf(GREEN "\nArquivo '%s' salvo com sucesso!\n" RESET, nome);
  return 0;
}

