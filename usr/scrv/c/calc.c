#include <stdio.h>

int main() {
    double a, b;
    char op;

    printf("Digite: número operador número (ex: 5 + 3): ");
    if (scanf("%lf %c %lf", &a, &op, &b) != 3) return 1;

    switch (op) {
        case '+': printf("= %.2f\n", a + b); break;
        case '-': printf("= %.2f\n", a - b); break;
        case '*': printf("= %.2f\n", a * b); break;
        case '/': 
            if (b != 0) printf("= %.2f\n", a / b);
            else printf("Erro: divisão por zero\n");
            break;
        default: printf("Operador inválido.\n");
    }
    return 0;
}

