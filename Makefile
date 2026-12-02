CXX = g++
CXXFLAGS = -Wall -Wextra -std=c++17
LDFLAGS = -lpthread

all: simulador

simulador: main.o entrada.o disco.o
	$(CXX) $(CXXFLAGS) main.o entrada.o disco.o -o simulador $(LDFLAGS)

pruebas_disco: pruebas_disco.o disco.o
	$(CXX) $(CXXFLAGS) pruebas_disco.o disco.o -o pruebas_disco $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

test: pruebas_disco
	./pruebas_disco

clean:
	rm -f *.o simulador pruebas_disco

.PHONY: all test clean
