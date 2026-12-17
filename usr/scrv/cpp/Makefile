CXX = g++
TARGETS =  advinhe hello calc conversor viewer editor clock cpu dcgrep senha
SRC = src/
DST = /root/
COMP = "Compilando: "

all: titulo $(TARGETS)

titulo:
	@echo "==============================="
	@echo "Super compilador via MAKE de programas em C++"
	@echo "para Sega Dorimukyasuto - SRCivani Build"
	@echo "==============================="
	@echo
	@echo "Copiando Menu de Aplicacoes: "
	cp $(SRC)*.sh $(DST)
	chmod +x $(DST)/*.sh
	@echo
	
hello: $(SRC)hello.cpp
	@echo $(COMP) hello.cpp
	$(CXX) $(SRC)hello.cpp -o $(DST)hello
	@echo

calc: $(SRC)calc.cpp
	@echo $(COMP) calc.cpp
	$(CXX) $(SRC)calc.cpp -o $(DST)calc
	@echo
	
conversor: $(SRC)conversor.cpp
	@echo $(COMP) conversor.cpp
	$(CXX) $(SRC)conversor.cpp -o $(DST)conversor
	@echo
	
viewer: $(SRC)viewer.cpp
	@echo $(COMP) viewer.cpp
	$(CXX) $(SRC)viewer.cpp -o $(DST)viewer
	@echo
	
editor: $(SRC)editor.cpp
	@echo $(COMP) editor.cpp
	$(CXX) $(SRC)editor.cpp -o $(DST)editor
	@echo
	
clock: $(SRC)clock.cpp
	@echo $(COMP) clock.cpp
	$(CXX) $(SRC)clock.cpp -o $(DST)clock
	@echo
	
cpu: $(SRC)cpu.cpp
	@echo $(COMP) cpu.cpp
	$(CXX) $(SRC)cpu.cpp -o $(DST)cpu
	@echo
	
dcgrep: $(SRC)dcgrep.cpp
	@echo $(COMP) dcgrep.cpp
	$(CXX) $(SRC)dcgrep.cpp -o $(DST)dcgrep
	@echo
	
senha: $(SRC)senha.cpp
	@echo $(COMP) senha.cpp
	$(CXX) $(SRC)senha.cpp -o $(DST)senha
	@echo
	
adivinhe: $(SRC)adivinhe.cpp
	@echo $(COMP) adivinhe.cpp
	$(CXX) $(SRC)adivinhe.cpp -o $(DST)adivinhe
	@echo
	
clean:
	@echo "==============================="
	@echo "Limpeza de todos programas C++: Iniciado"
	cd $(DST)
	rm -f $(TARGETS) menu_scrivani_cpp.sh
	@echo "Limpeza de todos programas C++: Concluido"	
	@echo "==============================="
