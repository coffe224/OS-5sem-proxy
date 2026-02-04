all: build run

build:
	gcc -D_GNU_SOURCE -Wall src/proxy.c src/parser.c src/parser.h -lpthread -o proxy

run:
	./proxy 5252

clean:
	rm proxy