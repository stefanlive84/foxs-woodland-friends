#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFPONDHOP_SRCDIR := $(APPSDIR)/plugins/fwf_pondhop
FWFPONDHOP_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_pondhop
FWFPONDHOP_SRC := $(call preprocess, $(FWFPONDHOP_SRCDIR)/SOURCES)
FWFPONDHOP_OBJ := $(call c2obj, $(FWFPONDHOP_SRC))
OTHER_SRC += $(FWFPONDHOP_SRC)
OTHER_INC += -I$(FWFPONDHOP_SRCDIR)
ROCKS += $(FWFPONDHOP_BUILDDIR)/fwf_pondhop.rock
$(FWFPONDHOP_BUILDDIR)/fwf_pondhop.rock: $(FWFPONDHOP_OBJ)
