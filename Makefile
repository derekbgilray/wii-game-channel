#---------------------------------------------------------------------------------
# Clear the implicit built in rules
#---------------------------------------------------------------------------------
.SUFFIXES:
#---------------------------------------------------------------------------------
ifeq ($(MAKECMDGOALS),test)
# PC-only tests, no Wii compiler needed
.PHONY: test
PC_SOURCES := $(addprefix source/,body.c character.c dot.c lab.c mii.c motion.c picker.c player.c sound.c text.c usbcam.c usbmic.c)
test:
	@mkdir -p build-test
	@# The console's Miis are read-only: fail if anything could write to its storage.
	@# The only exceptions are these exact lines, which talk to the USB system.
	@if grep -E 'ISFS_(Write|Create|Delete|Rename|SetAttr|Format|OPEN_WRITE|OPEN_RW)|IOS_(Open|Write|Ioctl)' source/* \
		| grep -vxFf tests/allowed_calls.txt | grep .; \
		then echo "source/ must never write to the Wii's storage"; exit 1; fi
	@if grep -n 'ISFS_Open' source/* | grep -v 'ISFS_OPEN_READ'; \
		then echo "ISFS_Open must use ISFS_OPEN_READ"; exit 1; fi
	@if grep -n '"/dev/' source/* | grep -v '"/dev/usb/ven"'; \
		then echo "source/ may only name the USB system"; exit 1; fi
	cc -Wall -Wextra -g -o build-test/test_dot tests/test_dot.c source/dot.c
	cc -Wall -Wextra -g -fsanitize=address,undefined -o build-test/test_mii tests/test_mii.c $(PC_SOURCES) -lm
	cc -Wall -Wextra -g -fsanitize=address,undefined -o build-test/test_lab tests/test_lab.c $(PC_SOURCES) -lm
	cc -Wall -Wextra -g -O1 -fsanitize=address,undefined -o build-test/test_cam tests/test_cam.c $(PC_SOURCES) -lm
	cc -Wall -Wextra -g -O1 -fsanitize=address,undefined -o build-test/test_sound tests/test_sound.c $(PC_SOURCES) -lm
	./build-test/test_dot
	./build-test/test_mii
	./build-test/test_lab
	./build-test/test_cam
	./build-test/test_sound
else

ifeq ($(strip $(DEVKITPPC)),)
$(error "Please set DEVKITPPC in your environment. export DEVKITPPC=<path to>devkitPPC")
endif

include $(DEVKITPPC)/wii_rules

#---------------------------------------------------------------------------------
# TARGET is the name of the output
# BUILD is the directory where object files & intermediate files will be placed
# SOURCES is a list of directories containing source code
# INCLUDES is a list of directories containing extra header files
#---------------------------------------------------------------------------------
TARGET		:=	wii-game-channel
BUILD		:=	build
SOURCES		:=	source
DATA		:=	data
INCLUDES	:=

#---------------------------------------------------------------------------------
# options for code generation
#---------------------------------------------------------------------------------

CFLAGS	= -g -O2 -Wall $(MACHDEP) $(INCLUDE)
CXXFLAGS	=	$(CFLAGS)

LDFLAGS	=	-g $(MACHDEP) -Wl,-Map,$(notdir $@).map -Wl,--wrap=IOS_Open

#---------------------------------------------------------------------------------
# any extra libraries we wish to link with the project
#---------------------------------------------------------------------------------
LIBS	:=	-lwiiuse -lbte -logc -lm

#---------------------------------------------------------------------------------
# list of directories containing libraries, this must be the top level containing
# include and lib
#---------------------------------------------------------------------------------
LIBDIRS	:=

#---------------------------------------------------------------------------------
# no real need to edit anything past this point unless you need to add additional
# rules for different file extensions
#---------------------------------------------------------------------------------
ifneq ($(BUILD),$(notdir $(CURDIR)))
#---------------------------------------------------------------------------------

export OUTPUT	:=	$(CURDIR)/$(TARGET)

export VPATH	:=	$(foreach dir,$(SOURCES),$(CURDIR)/$(dir)) \
					$(foreach dir,$(DATA),$(CURDIR)/$(dir))

export DEPSDIR	:=	$(CURDIR)/$(BUILD)

#---------------------------------------------------------------------------------
# automatically build a list of object files for our project
#---------------------------------------------------------------------------------
CFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.c)))
CPPFILES	:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.cpp)))
sFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.s)))
SFILES		:=	$(foreach dir,$(SOURCES),$(notdir $(wildcard $(dir)/*.S)))
BINFILES	:=	$(foreach dir,$(DATA),$(notdir $(wildcard $(dir)/*.*)))

#---------------------------------------------------------------------------------
# use CXX for linking C++ projects, CC for standard C
#---------------------------------------------------------------------------------
ifeq ($(strip $(CPPFILES)),)
	export LD	:=	$(CC)
else
	export LD	:=	$(CXX)
endif

export OFILES_BIN	:=	$(addsuffix .o,$(BINFILES))
export OFILES_SOURCES := $(CPPFILES:.cpp=.o) $(CFILES:.c=.o) $(sFILES:.s=.o) $(SFILES:.S=.o)
export OFILES := $(OFILES_BIN) $(OFILES_SOURCES)

export HFILES := $(addsuffix .h,$(subst .,_,$(BINFILES)))

#---------------------------------------------------------------------------------
# build a list of include paths
#---------------------------------------------------------------------------------
export INCLUDE	:=	$(foreach dir,$(INCLUDES), -iquote $(CURDIR)/$(dir)) \
					$(foreach dir,$(LIBDIRS),-I$(dir)/include) \
					-I$(CURDIR)/$(BUILD) \
					-I$(LIBOGC_INC)

#---------------------------------------------------------------------------------
# build a list of library paths
#---------------------------------------------------------------------------------
export LIBPATHS	:= -L$(LIBOGC_LIB) $(foreach dir,$(LIBDIRS),-L$(dir)/lib)

export OUTPUT	:=	$(CURDIR)/$(TARGET)
.PHONY: $(BUILD) clean run dist

#---------------------------------------------------------------------------------
$(BUILD):
	@[ -d $@ ] || mkdir -p $@
	@$(MAKE) --no-print-directory -C $(BUILD) -f $(CURDIR)/Makefile

#---------------------------------------------------------------------------------
clean:
	@echo clean ...
	@rm -fr $(BUILD) $(OUTPUT).elf $(OUTPUT).dol dist

#---------------------------------------------------------------------------------
run: $(BUILD)
	wiiload $(TARGET).dol

#---------------------------------------------------------------------------------
# stage an SD card layout: copy dist/apps to the root of the SD card
#---------------------------------------------------------------------------------
dist: $(BUILD)
	@mkdir -p dist/apps/$(TARGET)
	@cp $(OUTPUT).dol dist/apps/$(TARGET)/boot.dol
	@cp hbc/meta.xml dist/apps/$(TARGET)/meta.xml
	@echo staged dist/apps/$(TARGET)


#---------------------------------------------------------------------------------
else

DEPENDS	:=	$(OFILES:.o=.d)

#---------------------------------------------------------------------------------
# main targets
#---------------------------------------------------------------------------------
$(OUTPUT).dol: $(OUTPUT).elf
$(OUTPUT).elf: $(OFILES)

$(OFILES_SOURCES) : $(HFILES)

#---------------------------------------------------------------------------------
# This rule links in binary data with the .jpg extension
#---------------------------------------------------------------------------------
%.jpg.o	%_jpg.h :	%.jpg
#---------------------------------------------------------------------------------
	@echo $(notdir $<)
	$(bin2o)

-include $(DEPENDS)

#---------------------------------------------------------------------------------
endif
#---------------------------------------------------------------------------------

endif
