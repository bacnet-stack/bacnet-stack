# Makefile to build BACnet/IP LwIP library

# Executable file name
TARGET = bip-lwip
TEST_BIN = bip-lwip-test
TEST_SRC = ../../test/ports/lwip/src/main.c

SRC = bip.c

BACNET_DIR = ../../src
LWIP_DIR = /usr/include/lwip

CFLAGS += -I$(LWIP_DIR) -I$(BACNET_DIR)

OBJS += ${SRC:.c=.o}

all: Makefile $(TARGET) $(TEST_BIN)
	./$(TEST_BIN)

lib: $(TARGET)

$(TARGET): $(OBJS) Makefile
	${AR} rcs $@ $(OBJS)

$(TEST_BIN): $(OBJS) $(TEST_SRC)
	$(CC) $(CFLAGS) -o $@ $(TEST_SRC) $(OBJS)

.c.o:
	${CC} -c ${CFLAGS} $*.c -o $@

.PHONY: depend
depend:
	rm -f .depend
	${CC} -MM ${CFLAGS} *.c >> .depend

.PHONY: clean
clean:
	-rm -f core ${TARGET} ${OBJS} $(TARGET).map $(TEST_BIN)

.PHONY: include
include: .depend
