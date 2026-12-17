#!/bin/bash
CXX=g++
echo "==============================="
echo "Super compilador via BASH de programas em C++"
echo "para Sega Dorimukyasuto - Scrivani Build"
echo "==============================="

echo "Copiando Menu de Aplicacoes para: /root/menu_scrivani_cpp.sh"
cp src/menu_scrivani_cpp.sh /root/
chmod +x /root/menu_scrivani_cpp.sh
echo

for file in src/*.cpp; do
  exe=$(basename "${file%.cpp}")
  echo "Compilando $exe..."
  $CXX "$file" -o "/root/$exe"
done
