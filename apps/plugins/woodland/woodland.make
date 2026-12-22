#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
# Fox's Woodland Friends: virtual pet for the YP3.

WOODLAND_SRCDIR := $(APPSDIR)/plugins/woodland
WOODLAND_BUILDDIR := $(BUILDDIR)/apps/plugins/woodland
WOODLAND_SRC := $(call preprocess, $(WOODLAND_SRCDIR)/SOURCES)
WOODLAND_OBJ := $(call c2obj, $(WOODLAND_SRC))
OTHER_SRC += $(WOODLAND_SRC)
OTHER_INC += -I$(WOODLAND_SRCDIR)
ROCKS += $(WOODLAND_BUILDDIR)/woodland.rock
$(WOODLAND_BUILDDIR)/woodland.rock: $(WOODLAND_OBJ)
