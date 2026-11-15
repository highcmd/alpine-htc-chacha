#!/bin/sh
# gdk-pixbuf without glycin (glycin needs memfd_create, kernel >= 3.17):
# PNG/JPEG/GIF loaders built in, installed to /usr/local/lib (found before /usr/lib)
set -e
V=2.44.7
apk add -q meson glib-dev libpng-dev libjpeg-turbo-dev
cd /tmp
[ -d gdk-pixbuf-$V ] || wget -qO- https://download.gnome.org/sources/gdk-pixbuf/${V%.*}/gdk-pixbuf-$V.tar.xz | tar xJ
cd gdk-pixbuf-$V
[ -d out ] || meson setup out --prefix=/usr --buildtype=release -Dglycin=disabled -Dpng=enabled -Djpeg=enabled \
	-Dgif=enabled -Dtiff=disabled -Dothers=enabled -Dbuiltin_loaders=all -Dintrospection=disabled \
	-Dman=false -Ddocumentation=false -Dtests=false -Dinstalled_tests=false -Dthumbnailer=disabled
meson compile -C out gdk_pixbuf-2.0
cp -L out/gdk-pixbuf/libgdk_pixbuf-2.0.so.0 /usr/local/lib/
echo DONE
