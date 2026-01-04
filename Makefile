all:
	$(MAKE) -C src -f Makefiles/Makefile_mingw

clean:
	$(MAKE) -C src -f Makefiles/Makefile_mingw clean
