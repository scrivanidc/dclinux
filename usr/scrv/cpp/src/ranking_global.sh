idioma="$1"

cd /root

if [ "$idioma" = "pt" ]; then
  echo -e "\033[33m>> Consulta\033[0m \033[1;32mOnline\033[0m\033[33m: Carregando ranking global! Pode levar ate 15 segundos\033[0m \033[1;32m;)\033[0m"
else
  echo -e "\033[33m>>\033[0m \033[1;32mOnline\033[0m \033[33mcheck: Loading global ranking! May take up to 15 seconds\033[0m \033[1;32m;)\033[0m"
fi

carl "https://express-js-on-vercel-ebon-gamma.vercel.app/api/ranking" > ranking_global.txt

if grep -q '"nome"' ranking_global.txt; then
  sed 's/},{/}\
{/g' ranking_global.txt | grep '"nome"' > ranking_global_linhas.txt
  

  if [ "$idioma" = "pt" ]; then
    printf "\033[1;33m%-4s | %-6s | %-5s | %-10s | %-4s | %-10s | %-s\033[0m\n" "Pos." "Tempo" "Tent." "Data" "Pais" "Modo" "Nome" > ranking_global.txt
  else
    printf "\033[1;33m%-4s | %-6s | %-5s | %-10s | %-4s | %-10s | %-s\033[0m\n" "Pos." "Time " "Shots" "Date" "From" "Mode" "Name" > ranking_global.txt
  fi
  
  i=1
  cat ranking_global_linhas.txt | while read linha; do
    nome=$(echo "$linha" | sed -n 's/.*"nome":"\([^"]*\)".*/\1/p')
    tempo=$(echo "$linha" | sed -n 's/.*"tempo":\([0-9.]*\).*/\1/p')
    tentativas=$(echo "$linha" | sed -n 's/.*"tentativas":\([0-9]*\).*/\1/p')
    pais=$(echo "$linha" | sed -n 's/.*"pais":"\([^"]*\)".*/\1/p')
    modo=$(echo "$linha" | sed -n 's/.*"modo":"\([^"]*\)".*/\1/p')
    data=$(echo "$linha" | sed -n 's/.*"data":"\([^"]*\)".*/\1/p')
  
    # Formata posicao com zero a esquerda
    pos=$(printf "%02d." $i)
  
    # Exibe linha formatada
    printf "%-4s | %-6s | %-5s | %-10s | %-4s | %-10s | %-s\n" "$pos" "$tempo" "$tentativas" "$data" "$pais" "$modo" "$nome"
    i=$((i+1))
  done >> ranking_global.txt
  rm ranking_global_linhas.txt
else
  if [ "$idioma" = "pt" ]; then
    echo "Nao foi possível carregar o ranking online." > ranking_global.txt
  else
    echo "The online ranking could not be loaded." > ranking_global.txt
  fi
fi
