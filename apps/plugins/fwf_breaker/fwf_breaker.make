#             __________               __   ___.
#   Open      \______   \ ____   ____ |  | _\_ |__   _______  ___
#   Source     |       _//  _ \_/ ___\|  |/ /| __ \ /  _ \  \/  /
#   Jukebox    |    |   (  <_> )  \___|    < | \_\ (  <_> > <  <
#   Firmware   |____|_  /\____/ \___  >__|_ \|___  /\____/__/\_ \
#                     \/            \/     \/    \/            \/
#
FWFBREAKER_SRCDIR := $(APPSDIR)/plugins/fwf_breaker
FWFBREAKER_BUILDDIR := $(BUILDDIR)/apps/plugins/fwf_breaker
FWFBREAKER_SRC := $(call preprocess, $(FWFBREAKER_SRCDIR)/SOURCES)
FWFBREAKER_OBJ := $(call c2obj, $(FWFBREAKER_SRC))
OTHER_SRC += $(FWFBREAKER_SRC)
OTHER_INC += -I$(FWFBREAKER_SRCDIR)
ROCKS += $(FWFBREAKER_BUILDDIR)/fwf_breaker.rock
$(FWFBREAKER_BUILDDIR)/fwf_breaker.rock: $(FWFBREAKER_OBJ)
