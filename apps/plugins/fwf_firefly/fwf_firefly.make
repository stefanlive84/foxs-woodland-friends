#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFFIREFLY_SRCDIR := $(APPSDIR)/plugins/fwf_firefly
FWFFIREFLY_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_firefly
FWFFIREFLY_SRC := $(call preprocess, $(FWFFIREFLY_SRCDIR)/SOURCES)
FWFFIREFLY_OBJ := $(call c2obj, $(FWFFIREFLY_SRC))
OTHER_SRC += $(FWFFIREFLY_SRC)
OTHER_INC += -I$(FWFFIREFLY_SRCDIR)
ROCKS += $(FWFFIREFLY_BUILDDIR)/fwf_firefly.rock
$(FWFFIREFLY_BUILDDIR)/fwf_firefly.rock: $(FWFFIREFLY_OBJ)
