#include <cstdio>

#define RESET   "\033[0m"
#define RED     "\033[31m"
#define GREEN   "\033[32m"
#define YELLOW  "\033[33m"
#define CYAN    "\033[36m"
#define BOLD    "\033[1m"

int main() {
  int escolha;
  float valor;

  std::printf(CYAN BOLD "=== Conversor de Unidades ===\n" RESET);
  std::puts(YELLOW "1: km -> milhas" RESET);
  std::puts(YELLOW "2: milhas -> km" RESET);
  std::puts(YELLOW "3: Celsius -> Fahrenheit" RESET);
  std::puts(YELLOW "4: Fahrenheit -> Celsius" RESET);
  std::puts(YELLOW "5: kg -> libras" RESET);
  std::puts(YELLOW "6: libras -> kg" RESET);
  std::puts(YELLOW "7: metros -> pes" RESET);
  std::puts(YELLOW "8: pes -> metros" RESET);
  std::printf(YELLOW "Escolha uma opcao: " RESET);
  std::scanf("%d", &escolha);

  std::printf(YELLOW "Digite o valor: " RESET);
  std::scanf("%f", &valor);

  std::printf(GREEN "\nResultado: " RESET);
  switch(escolha) {
    case 1: std::printf("Milhas: %.2f\n", valor * 0.621371); break;
    case 2: std::printf("Km: %.2f\n", valor / 0.621371); break;
    case 3: std::printf("Fahrenheit: %.2f\n", valor * 9/5 + 32); break;
    case 4: std::printf("Celsius: %.2f\n", (valor - 32) * 5/9); break;
    case 5: std::printf("Libras: %.2f\n", valor * 2.20462); break;
    case 6: std::printf("Kg: %.2f\n", valor / 2.20462); break;
    case 7: std::printf("Pes: %.2f\n", valor * 3.28084); break;
    case 8: std::printf("Metros: %.2f\n", valor / 3.28084); break;
    default: std::printf(RED "Opcao invalida.\n" RESET);
  }

  return 0;
}
