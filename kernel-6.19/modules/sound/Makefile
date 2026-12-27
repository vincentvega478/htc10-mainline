obj-m := snd-soc-htc-tfa9888.o snd-soc-htc-pme.o dtlive.o
snd-soc-htc-tfa9888-y := tfa9888.o tfa/tfa_container.o tfa/tfa_dsp.o tfa/tfa9888_init.o \
	tfa/tfa9887_init.o tfa/tfa9887B_init.o tfa/tfa9890_init.o tfa/tfa9891_init.o tfa/tfa9897_init.o
ccflags-y += -I$(src)/tfa -Wno-missing-prototypes -Wno-missing-declarations -Wno-implicit-fallthrough
snd-soc-htc-pme-y := pme-card.o
