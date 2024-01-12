CXX=g++
PROG=lzw-compress
OBJS=lzw-compress.o lzw-core.o
BITWIDTH?=12
CFLAGS=-O0 -g -Wall -DLZW_MAX_CODE_WIDTH=$(BITWIDTH)

YELLOW='\033[1;33m'
NC='\033[0m'

.PHONY: clean build test fuzz

all: clean build test

build: $(PROG)

FORCE:

%.o: %.cpp
	$(CXX) $(CFLAGS) -o $(notdir $@) -c $<

$(PROG): $(OBJS)
	$(CXX) $(CFLAGS) -o $(PROG) $(OBJS)

test: build 
	./$(PROG) --verbose -c tests/AaAx64.txt -o FOO.txt.lzw
	./$(PROG) --verbose -d FOO.txt.lzw -o FOO.txt
	diff -s FOO.txt tests/AaAx64.txt 
	./$(PROG) --verbose -c tests/abra.txt -o FOO.txt.lzw
	./$(PROG) --verbose -d FOO.txt.lzw -o FOO.txt
	diff -s FOO.txt tests/abra.txt 
	./$(PROG) --verbose -c tests/lzw.h.txt -o FOO.txt.lzw
	./$(PROG) --verbose -d FOO.txt.lzw -o FOO.txt
	diff -s FOO.txt tests/lzw.h.txt 
	./$(PROG) --verbose -c tests/Taming.txt -o FOO.txt.lzw
	./$(PROG) --verbose -d FOO.txt.lzw -o FOO.txt
	diff -s FOO.txt tests/Taming.txt 

 
data: build 
	./$(PROG)  -c tests/lzw.h.txt -o FOO.txt.lzw -t

clean:
	@echo -e $(YELLOW)Cleaning$(NC)
	rm -f $(PROG) *.o core core.* FOO.txt FOO.txt.lzw
