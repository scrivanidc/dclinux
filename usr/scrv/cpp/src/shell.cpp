#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>

bool comando_perigoso(const char* cmd) {
  return std::strstr(cmd, "rm /") || std::strstr(cmd, "shutdown") || std::strstr(cmd, "mkfs");
}

void salvar_historico(const char* cmd) {
  std::ofstream log(".mini_shell_history", std::ios::app);
  if (log) log << cmd << "\n";
}

void mostrar_ajuda() {
  std::puts("\033[1;34mComandos internos disponíveis:\033[0m");
  std::puts("  \033[1;32majuda\033[0m     → mostra esta ajuda");
  std::puts("  \033[1;32mlimpar\033[0m    → limpa a tela");
  std::puts("  \033[1;32mversao\033[0m    → mostra versao do shell");
  std::puts("  \033[1;32mhist\033[0m      → exibe historico de comandos");
  std::puts("  \033[1;32msair\033[0m      → encerra o shell");
}

void mostrar_historico() {
  std::ifstream log(".mini_shell_history");
  if (!log) {
    std::puts("\033[1;31mNenhum historico encontrado.\033[0m");
    return;
  }
  std::puts("\033[1;36mHistorico de comandos:\033[0m");
  std::string linha;
  while (std::getline(log, linha)) {
    std::printf("  \033[1;37m%s\033[0m\n", linha.c_str());
  }
}

int main() {
  char comando[256];

  std::puts("\033[1;36m🖥️ Mini Shell \033[0m");
  std::puts("\033[1;33mDigite comandos como no terminal. Use '\033[1;31msair\033[0m\033[1;33m' para encerrar.\033[0m");

  while (true) {
    std::printf("\033[1;32m>>\033[0m ");
    std::scanf(" %[^\n]", comando);

    if (std::strcmp(comando, "sair") == 0) {
      std::puts("\033[1;31mEncerrando Mini Shell...\033[0m");
      break;
    }

    if (std::strcmp(comando, "ajuda") == 0) {
      mostrar_ajuda();
      continue;
    }

    if (std::strcmp(comando, "limpar") == 0) {
      std::system("clear");
      continue;
    }

    if (std::strcmp(comando, "versao") == 0) {
      std::puts("\033[1;36mMini Shell Scrivani v1.0 - Outubro 2025\033[0m");
      continue;
    }

    if (std::strcmp(comando, "hist") == 0) {
      mostrar_historico();
      continue;
    }

    if (comando_perigoso(comando)) {
      std::puts("\033[1;31m⚠️ Comando bloqueado por seguranca.\033[0m");
      continue;
    }

    salvar_historico(comando);

    int resultado = std::system(comando);
    if (resultado == -1) {
      std::puts("\033[1;31mErro ao executar comando.\033[0m");
    }
  }

  return 0;
}
