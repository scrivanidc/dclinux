#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cctype>

int main() {
  int tamanho;

  std::printf("\033[1;36m🔐 Gerador de Senhas Seguras - Scrivani Builds\033[0m\n");
  std::printf("\033[1;33mDigite o tamanho da senha desejada:\033[0m ");
  if (std::scanf("%d", &tamanho) != 1 || tamanho <= 0) {
    std::printf("\033[1;31mEntrada inválida. Tente novamente com um número positivo.\033[0m\n");
    return 1;
  }

  const char* chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!@#$%&*()-_=+[]{}<>?/|";
  const int charset_size = std::strlen(chars);

  std::srand(std::time(NULL));

  std::printf("\n\033[1;32mSenha gerada:\033[0m ");
  for (int i = 0; i < tamanho; ++i) {
    std::printf("\033[1;37m%c\033[0m", chars[std::rand() % charset_size]);
  }

  std::printf("\n\033[1;34mUse com responsabilidade! 😎\033[0m\n");
  return 0;
}
