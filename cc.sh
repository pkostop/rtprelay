#sudo apt install libevent-2.1-7

gcc -fsanitize=address -O1 -fno-omit-frame-pointer -g main.c rtprelay.c -o main $(pkg-config --cflags --libs glib-2.0) -levent
