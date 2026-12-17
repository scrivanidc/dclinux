#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cctype>

#define RESET   "\033[0m"
#define GREEN   "\033[32m"
#define RED     "\033[31m"
#define CYAN    "\033[36m"
#define YELLOW  "\033[33m"
#define BOLD    "\033[1m"

float resultado_anterior = 0;
bool primeira_vez = true;

float avaliar_expressao(const char* expr) {
  float valores[100];
  char operadores[100];
  int v = 0, o = 0;

  const char* p = expr;
  while (*p) {
    while (isspace(*p)) ++p;

    if (isdigit(*p) || *p == '.') {
      char* fim;
      float num = strtod(p, &fim);
      valores[v++] = num;
      p = fim;
    } else if (strchr("+-*/", *p)) {
      operadores[o++] = *p;
      ++p;
    } else {
      ++p;
    }
  }

  // Primeiro resolve * e /
  for (int i = 0; i < o; ++i) {
    if (operadores[i] == '*' || operadores[i] == '/') {
      float res = (operadores[i] == '*') ? valores[i] * valores[i+1]
                                         : (valores[i+1] == 0 ? 0 : valores[i] / valores[i+1]);
      valores[i] = res;
      for (int j = i+1; j < v-1; ++j) valores[j] = valores[j+1];
      for (int j = i; j < o-1; ++j) operadores[j] = operadores[j+1];
      --v; --o; --i;
    }
  }

  // Depois resolve + e -
  float resultado = valores[0];
  for (int i = 0; i < o; ++i) {
    resultado = (operadores[i] == '+') ? resultado + valores[i+1]
                                       : resultado - valores[i+1];
  }

  return resultado;
}

int main() {
  char entrada[256];

  std::printf(CYAN BOLD "Calculadora Scrivani Acumuladora\n" RESET);
  std::printf(YELLOW "Digite 'E' para sair. Para limpar tudo, digite 0 e pressione ENTER.\n" RESET);

  while (true) {
    if (!primeira_vez) {
      std::printf(CYAN "Voce tem %.0f, adicione o restante da expressao (ex: +10 ou *30+50):\n" RESET, resultado_anterior);
    } else {
      primeira_vez = false;
    }

    std::printf(CYAN BOLD "Digite expressao: " RESET);
    std::fgets(entrada, sizeof(entrada), stdin);

    // Remove \n do final
    entrada[strcspn(entrada, "\n")] = '\0';

    if (entrada[0] == 'E' || entrada[0] == 'e') break;

											
    if (strcmp(entrada, "0") == 0) {
      resultado_anterior = 0;
      std::printf(YELLOW "Acumulador zerado.\n" RESET);
      primeira_vez = true;
      continue;
    }

    if (strlen(entrada) == 0) {
      std::printf(RED "Expressao vazia. Tente novamente.\n" RESET);
      continue;
    }

    char expressao[300];
    if (strchr("+-*/", entrada[0])) {
														   
						  
									   
      std::sprintf(expressao, "%.2f%s", resultado_anterior, entrada);
			  
															
	   
    } else {
      std::strncpy(expressao, entrada, sizeof(expressao));
    }

    float resultado = avaliar_expressao(expressao);

    if (resultado == (int)resultado)
      std::printf(GREEN "Resultado: %d\n" RESET, (int)resultado);
    else
      std::printf(GREEN "Resultado: %.2f\n" RESET, resultado);

    resultado_anterior = resultado;
  }

  std::printf(CYAN BOLD "\nEncerrando calculadora. Ate logo!\n" RESET);
  return 0;
}
