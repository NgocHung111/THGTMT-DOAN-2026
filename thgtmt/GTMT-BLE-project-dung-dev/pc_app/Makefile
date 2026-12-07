# Linux: make              Windows: MSYS2 "UCRT64" terminal, then make (see HuongDan/3_Hanh_app_pc_sql.md)
CFLAGS ?= -Wall -Wextra -O2
COMMON  = serial.o proto.o db.o link.o log.o

ifeq ($(OS),Windows_NT)
EXE      = .exe
GUI_LIBS = -lraylib -lopengl32 -lgdi32 -lwinmm
CFLAGS  += -D__USE_MINGW_ANSI_STDIO=1        # sscanf/printf must handle "nan"
else
GUI_LIBS = -lraylib -lm
endif

all: pcapp$(EXE) pcapp_gui$(EXE)

pcapp$(EXE): main.o $(COMMON)
	$(CC) $(LDFLAGS) -o $@ $^ -lsqlite3

pcapp_gui$(EXE): gui.o $(COMMON)
	$(CC) $(LDFLAGS) -o $@ $^ -lsqlite3 $(GUI_LIBS)

gui.o: CFLAGS += -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unused-but-set-variable   # raygui.h warnings
main.o gui.o $(COMMON): $(wildcard *.h)

clean:
	rm -f pcapp pcapp_gui pcapp.exe pcapp_gui.exe *.o
