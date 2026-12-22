#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFDANDELION_SRCDIR := $(APPSDIR)/plugins/fwf_dandelion
FWFDANDELION_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_dandelion
FWFDANDELION_SRC := $(call preprocess, $(FWFDANDELION_SRCDIR)/SOURCES)
FWFDANDELION_OBJ := $(call c2obj, $(FWFDANDELION_SRC))
OTHER_SRC += $(FWFDANDELION_SRC)
OTHER_INC += -I$(FWFDANDELION_SRCDIR)
ROCKS += $(FWFDANDELION_BUILDDIR)/fwf_dandelion.rock
$(FWFDANDELION_BUILDDIR)/fwf_dandelion.rock: $(FWFDANDELION_OBJ)
