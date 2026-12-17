#include <stdio.h>
#include <stdlib.h>
#include <time.h>

int main() {
    int num, palpite, tentativas = 0;
    srand(time(NULL));
    num = rand() % 100 + 1;

    printf("Adivinhe o número (1 a 100):\n");
    do {
        printf("Seu palpite: ");
        scanf("%d", &palpite);
        tentativas++;
        if (palpite > num) printf("Muito alto!\n");
        else if (palpite < num) printf("Muito baixo!\n");
        else printf("Correto! (%d tentativas)\n", tentativas);
    } while (palpite != num);
    return 0;
}

