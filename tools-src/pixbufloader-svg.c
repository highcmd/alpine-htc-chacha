/*
 * pixbufloader-svg - gdk-pixbuf SVG loader module on top of librsvg, for the
 * HTC ChaCha. Alpine's gdk-pixbuf and librsvg leave SVG to glycin, which
 * needs memfd_create (kernel >= 3.17); the ChaCha runs 2.6.39. GTK needs SVG
 * for symbolic icons and XFCE for its default wallpaper.
 *
 * Build: gcc -shared -fPIC -O2 -o libpixbufloader-svg.so pixbufloader-svg.c \
 *        $(pkg-config --cflags --libs gdk-pixbuf-2.0 librsvg-2.0)
 * Install into the loaders directory and run gdk-pixbuf-query-loaders --update-cache.
 */
#define GDK_PIXBUF_ENABLE_BACKEND
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gdk-pixbuf/gdk-pixbuf-io.h>
#include <librsvg/rsvg.h>
#include <string.h>

typedef struct {
	GdkPixbufModuleSizeFunc size_func;
	GdkPixbufModulePreparedFunc prepared_func;
	GdkPixbufModuleUpdatedFunc updated_func;
	gpointer user_data;
	GByteArray *data;
} Ctx;

static gpointer begin_load(GdkPixbufModuleSizeFunc size_func,
			   GdkPixbufModulePreparedFunc prepared_func,
			   GdkPixbufModuleUpdatedFunc updated_func,
			   gpointer user_data, GError **error)
{
	Ctx *c = g_new0(Ctx, 1);

	c->size_func = size_func;
	c->prepared_func = prepared_func;
	c->updated_func = updated_func;
	c->user_data = user_data;
	c->data = g_byte_array_new();
	return c;
}

static gboolean load_increment(gpointer ctx, const guchar *buf, guint size, GError **error)
{
	g_byte_array_append(((Ctx *)ctx)->data, buf, size);
	return TRUE;
}

/* cairo ARGB32 (premultiplied, native endian) -> pixbuf RGBA */
static GdkPixbuf *surface_to_pixbuf(cairo_surface_t *s, int w, int h)
{
	GdkPixbuf *pb = gdk_pixbuf_new(GDK_COLORSPACE_RGB, TRUE, 8, w, h);
	int sstride = cairo_image_surface_get_stride(s), x, y;
	int dstride = gdk_pixbuf_get_rowstride(pb);
	guchar *src = cairo_image_surface_get_data(s);
	guchar *dst = gdk_pixbuf_get_pixels(pb);

	for (y = 0; y < h; y++) {
		guint32 *sp = (guint32 *)(src + y * sstride);
		guchar *dp = dst + y * dstride;

		for (x = 0; x < w; x++) {
			guint32 p = sp[x];
			guint a = p >> 24;

			dp[3] = a;
			if (a) {
				dp[0] = (((p >> 16) & 0xff) * 255 + a / 2) / a;
				dp[1] = (((p >> 8) & 0xff) * 255 + a / 2) / a;
				dp[2] = ((p & 0xff) * 255 + a / 2) / a;
			} else
				dp[0] = dp[1] = dp[2] = 0;
			dp += 4;
		}
	}
	return pb;
}

static gboolean stop_load(gpointer ctx, GError **error)
{
	Ctx *c = ctx;
	RsvgHandle *h;
	RsvgRectangle vp;
	cairo_surface_t *s;
	cairo_t *cr;
	GdkPixbuf *pb = NULL;
	gdouble dw, dh;
	int w, h_px;
	gboolean ok = FALSE;

	h = rsvg_handle_new_from_data(c->data->data, c->data->len, error);
	if (!h)
		goto out;
	if (!rsvg_handle_get_intrinsic_size_in_pixels(h, &dw, &dh)) {
		RsvgRectangle ink, logical;

		/* no width/height: use the viewBox, as librsvg's own loader does */
		rsvg_handle_get_geometry_for_layer(h, NULL, &(RsvgRectangle){0, 0, 1, 1},
						   &ink, &logical, NULL);
		dw = logical.width;
		dh = logical.height;
	}
	w = dw > 0 ? (int)(dw + 0.5) : 16;
	h_px = dh > 0 ? (int)(dh + 0.5) : 16;
	if (c->size_func)
		c->size_func(&w, &h_px, c->user_data);
	if (w <= 0 || h_px <= 0) {
		g_set_error(error, GDK_PIXBUF_ERROR, GDK_PIXBUF_ERROR_CORRUPT_IMAGE,
			    "SVG has no size");
		goto out;
	}

	s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h_px);
	cr = cairo_create(s);
	vp = (RsvgRectangle){0, 0, w, h_px};
	ok = rsvg_handle_render_document(h, cr, &vp, error);
	cairo_destroy(cr);
	cairo_surface_flush(s);
	if (ok) {
		pb = surface_to_pixbuf(s, w, h_px);
		if (c->prepared_func)
			c->prepared_func(pb, NULL, c->user_data);
		if (c->updated_func)
			c->updated_func(pb, 0, 0, w, h_px, c->user_data);
		g_object_unref(pb);
	}
	cairo_surface_destroy(s);
out:
	if (h)
		g_object_unref(h);
	g_byte_array_free(c->data, TRUE);
	g_free(c);
	return ok;
}

G_MODULE_EXPORT void fill_vtable(GdkPixbufModule *module)
{
	module->begin_load = begin_load;
	module->stop_load = stop_load;
	module->load_increment = load_increment;
}

G_MODULE_EXPORT void fill_info(GdkPixbufFormat *info)
{
	static GdkPixbufModulePattern signature[] = {
		{" <svg", "*    ", 100},
		{" <!DOCTYPE svg", "*             ", 100},
		{"<?xml", NULL, 50},
		{NULL, NULL, 0}
	};
	static gchar *mime_types[] = {"image/svg+xml", "image/svg", "image/svg-xml",
				      "image/vnd.adobe.svg+xml", "text/xml-svg",
				      "image/svg+xml-compressed", NULL};
	static gchar *extensions[] = {"svg", "svgz", "svg.gz", NULL};

	info->name = "svg";
	info->signature = signature;
	info->description = "Scalable Vector Graphics";
	info->mime_types = mime_types;
	info->extensions = extensions;
	info->flags = GDK_PIXBUF_FORMAT_SCALABLE | GDK_PIXBUF_FORMAT_THREADSAFE;
	info->license = "LGPL";
}
