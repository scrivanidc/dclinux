#include <cstdio>
#include <cstring>

int main() {
  char nome[100], palavra[50], linha[256];
  std::printf("\033[1;36m📁 Buscador de Palavras - Scrivani Builds\033[0m\n");

  std::printf("\033[1;33mNome do arquivo:\033[0m ");
  std::scanf("%99s", nome);

  std::printf("\033[1;33mPalavra a buscar:\033[0m ");
  std::scanf("%49s", palavra);

  FILE* f = std::fopen(nome, "r");
  if (!f) {
    std::printf("\033[1;31mArquivo nao encontrado: %s\033[0m\n", nome);
    return 1;
  }

  int linha_num = 0;
  int achou = 0;

  std::printf("\n\033[1;32mResultados encontrados:\033[0m\n");
  while (std::fgets(linha, sizeof(linha), f)) {
    linha_num++;
    if (std::strstr(linha, palavra)) {
      achou++;
      std::printf("\033[1;34mLinha %d:\033[0m %s", linha_num, linha);
    }
  }

  std::fclose(f);

  if (achou == 0) {
    std::printf("\n\033[1;31mNenhuma ocorrencia da palavra \"%s\" foi encontrada.\033[0m\n", palavra);
  } else {
    std::printf("\n\033[1;32mTotal de ocorrencias: %d\033[0m\n", achou);
  }

  std::printf("\033[1;36mBusca concluida. 🧠\033[0m\n");
  return 0;
}


