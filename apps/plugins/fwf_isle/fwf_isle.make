#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFISLE_SRCDIR := $(APPSDIR)/plugins/fwf_isle
FWFISLE_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_isle
FWFISLE_SRC := $(call preprocess, $(FWFISLE_SRCDIR)/SOURCES)
FWFISLE_OBJ := $(call c2obj, $(FWFISLE_SRC))
OTHER_SRC += $(FWFISLE_SRC)
OTHER_INC += -I$(FWFISLE_SRCDIR)
ROCKS += $(FWFISLE_BUILDDIR)/fwf_isle.rock
$(FWFISLE_BUILDDIR)/fwf_isle.rock: $(FWFISLE_OBJ)
