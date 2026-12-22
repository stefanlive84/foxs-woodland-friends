#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFBURROW_SRCDIR := $(APPSDIR)/plugins/fwf_burrow
FWFBURROW_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_burrow
FWFBURROW_SRC := $(call preprocess, $(FWFBURROW_SRCDIR)/SOURCES)
FWFBURROW_OBJ := $(call c2obj, $(FWFBURROW_SRC))
OTHER_SRC += $(FWFBURROW_SRC)
OTHER_INC += -I$(FWFBURROW_SRCDIR)
ROCKS += $(FWFBURROW_BUILDDIR)/fwf_burrow.rock
$(FWFBURROW_BUILDDIR)/fwf_burrow.rock: $(FWFBURROW_OBJ)
