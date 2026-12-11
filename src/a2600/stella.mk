#
# stella.mk - Stella 2014 Atari 2600 core source list for BM2600.
#

STELLA_C_SRCS := \
	src/emucore/Thumbulator.c \
	compat/file_stream_shim.c

STELLA_CXX_SRCS := \
	src/common/Base.cxx \
	src/common/Sound.cxx \
	src/emucore/AtariVox.cxx \
	src/emucore/Booster.cxx \
	src/emucore/Cart.cxx \
	src/emucore/CartARM.cxx \
	src/emucore/Cart0840.cxx \
	src/emucore/Cart0FA0.cxx \
	src/emucore/Cart03E0.cxx \
	src/emucore/CartWD.cxx \
	src/emucore/Cart2K.cxx \
	src/emucore/Cart3E.cxx \
	src/emucore/Cart3EX.cxx \
	src/emucore/Cart3EPlus.cxx \
	src/emucore/Cart3F.cxx \
	src/emucore/Cart4A50.cxx \
	src/emucore/Cart4K.cxx \
	src/emucore/Cart4KSC.cxx \
	src/emucore/CartAR.cxx \
	src/emucore/CartBF.cxx \
	src/emucore/CartBFSC.cxx \
	src/emucore/CartBUS.cxx \
	src/emucore/CartCDF.cxx \
	src/emucore/CartCM.cxx \
	src/emucore/CartCTY.cxx \
	src/emucore/CartCV.cxx \
	src/emucore/CartDF.cxx \
	src/emucore/CartDFSC.cxx \
	src/emucore/CartDPC.cxx \
	src/emucore/CartDPCPlus.cxx \
	src/emucore/CartE0.cxx \
	src/emucore/CartE7.cxx \
	src/emucore/CartEF.cxx \
	src/emucore/CartEnhanced.cxx \
	src/emucore/CartEFSC.cxx \
	src/emucore/CartF0.cxx \
	src/emucore/CartF4.cxx \
	src/emucore/CartF4SC.cxx \
	src/emucore/CartF6.cxx \
	src/emucore/CartF6SC.cxx \
	src/emucore/CartF8.cxx \
	src/emucore/CartF8SC.cxx \
	src/emucore/CartFA.cxx \
	src/emucore/CartFA2.cxx \
	src/emucore/CartFC.cxx \
	src/emucore/CartFE.cxx \
	src/emucore/CartGL.cxx \
	src/emucore/CartMC.cxx \
	src/emucore/CartMDM.cxx \
	src/emucore/CartMVC.cxx \
	src/emucore/CartSB.cxx \
	src/emucore/CartTVBoy.cxx \
	src/emucore/CartUA.cxx \
	src/emucore/CartX07.cxx \
	src/emucore/CompuMate.cxx \
	src/emucore/Console.cxx \
	src/emucore/Control.cxx \
	src/emucore/Driving.cxx \
	src/emucore/Genesis.cxx \
	src/emucore/Joystick.cxx \
	src/emucore/Keyboard.cxx \
	src/emucore/KidVid.cxx \
	src/emucore/M6502.cxx \
	src/emucore/M6532.cxx \
	src/emucore/MD5.cxx \
	src/emucore/MindLink.cxx \
	src/emucore/MT24LC256.cxx \
	src/emucore/NullDev.cxx \
	src/emucore/Paddles.cxx \
	src/emucore/QuadTari.cxx \
	src/emucore/Props.cxx \
	src/emucore/PropsSet.cxx \
	src/emucore/Random.cxx \
	src/emucore/SaveKey.cxx \
	src/emucore/Serializer.cxx \
	src/emucore/Settings.cxx \
	src/emucore/StateManager.cxx \
	src/emucore/Switches.cxx \
	src/emucore/System.cxx \
	src/emucore/TIA.cxx \
	src/emucore/TIASnd.cxx \
	src/emucore/TIATables.cxx \
	src/emucore/TrackBall.cxx
