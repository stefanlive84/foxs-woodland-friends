#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFCATERPILLAR_SRCDIR := $(APPSDIR)/plugins/fwf_caterpillar
FWFCATERPILLAR_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_caterpillar
FWFCATERPILLAR_SRC := $(call preprocess, $(FWFCATERPILLAR_SRCDIR)/SOURCES)
FWFCATERPILLAR_OBJ := $(call c2obj, $(FWFCATERPILLAR_SRC))
OTHER_SRC += $(FWFCATERPILLAR_SRC)
OTHER_INC += -I$(FWFCATERPILLAR_SRCDIR)
ROCKS += $(FWFCATERPILLAR_BUILDDIR)/fwf_caterpillar.rock
$(FWFCATERPILLAR_BUILDDIR)/fwf_caterpillar.rock: $(FWFCATERPILLAR_OBJ)
