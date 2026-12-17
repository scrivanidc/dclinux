#!/bin/bash
cd /root/

while true; do
  clear
  echo -e "\033[1;34m===================================================\033[0m"
  echo -e "\033[1;33m   🚀 Menu de Aplicacoes - Scrivani Builds 🚀\033[0m"
  echo -e "\033[1;34m===================================================\033[0m"
  echo -e "\033[1;32m 1)\033[0m Adivinhe Rapido LinuxDC \033[36m(Online Leaderboards)\033[0m"
  echo -e "\033[1;32m 2)\033[0m Conversor de Unidades"
  echo -e "\033[1;32m 3)\033[0m Visualizador de Arquivos"
  echo -e "\033[1;32m 4)\033[0m Editor de Texto"
  echo -e "\033[1;32m 5)\033[0m Relogio Digital"
  echo -e "\033[1;32m 6)\033[0m Monitor de CPU"
  echo -e "\033[1;32m 7)\033[0m Buscador de Palavras"
  echo -e "\033[1;32m 8)\033[0m Gerador de Senhas"
  echo -e "\033[1;32m 9)\033[0m Calculadora"
  echo -e "\033[1;31m 0)\033[0m Sair"
  echo -ne "\n\033[1;33mEscolha uma opcao:\033[0m "
  read opcao

  case $opcao in
    1) ./adivinhe ;;
    2) ./conversor ;;
    3) ./viewer ;;
    4) ./editor ;;
    5) ./clock ;;
    6) ./cpu ;;
    7) ./dcgrep ;;
    8) ./senha ;;
    9) ./calc ;;
    0) echo -e "\033[1;31mSaindo...\033[0m"; break ;;
    *) echo -e "\033[1;31mOpcao invalida.\033[0m" ;;
  esac

  echo -e "\n\033[1;34mPressione ENTER para continuar...\033[0m"
  read
done
