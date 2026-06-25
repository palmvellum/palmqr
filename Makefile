# PalmQR Card — prc-tools build
#
# Requires prc-tools on PATH (m68k-palmos-gcc, pilrc, build-prc).
# With prc-tools-remote these are wrapper scripts that run inside Docker.

CC      = m68k-palmos-gcc
PILRC   = pilrc
BUILDPRC= build-prc

NAME    = PalmQR
CREATOR = PQRc

SRCDIR  = src
OUTDIR  = build

CFLAGS  = -O2 -DNDEBUG -I$(SRCDIR) -include $(SRCDIR)/palmqr_compat.h

OBJS    = $(OUTDIR)/palmqr.o $(OUTDIR)/qrcodegen.o
PRC     = $(OUTDIR)/$(NAME).prc

all: $(PRC)

$(OUTDIR):
	mkdir -p $(OUTDIR)

$(OUTDIR)/%.o: $(SRCDIR)/%.c | $(OUTDIR)
	$(CC) $(CFLAGS) -c $< -o $@

# pilrc emits one or more .bin resource files into build/
$(OUTDIR)/.res.stamp: $(SRCDIR)/palmqr.rcp $(SRCDIR)/palmqr_res.h | $(OUTDIR)
	$(PILRC) -I $(SRCDIR) $(SRCDIR)/palmqr.rcp $(OUTDIR)
	touch $@

$(PRC): $(OBJS) $(OUTDIR)/.res.stamp
	$(CC) $(CFLAGS) $(OBJS) -o $(OUTDIR)/palmqr
	$(BUILDPRC) $(PRC) "$(NAME)" $(CREATOR) $(OUTDIR)/palmqr $(OUTDIR)/*.bin

clean:
	rm -rf $(OUTDIR)/*.o $(OUTDIR)/*.bin $(OUTDIR)/palmqr $(PRC) $(OUTDIR)/.res.stamp

.PHONY: all clean
