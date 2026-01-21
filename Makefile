.PHONY: all clean

all:
	g++ -std=c++26 -freflection -o app main.cpp

clean:
	rm -f app
