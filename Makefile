CC=${RISCV}/buildroot/output/host/bin/riscv64-buildroot-linux-gnu-gcc
#CC=gcc
CFLAGS= --static -g

DEPS = $(wildcard *.h)

ping_req_example: $(HEAD_LIB) xemaclite.o ping_req_example.o
	$(CC) -o $@ $^ $(CFLAGS)


.PHONY: clean
clean:
	rm -f ./*.o
	rm ping_req_example