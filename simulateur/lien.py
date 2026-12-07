# Script PlatformIO de l'environnement « simu » : édition de liens statique, pour que
# program.exe se lance sans les DLL de MinGW dans le PATH.
Import("env")
env.Append(LINKFLAGS=["-static"])
