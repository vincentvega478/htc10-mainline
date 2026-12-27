# patch.py DIR: applies our change to phoc 0.59.0 in DIR/src: when the picture turns, the old picture covers the screen and fades out, instead of black; it turns along (turn.c)
import os,shutil,sys
D=sys.argv[1]+'/src/'; HERE=os.path.dirname(os.path.abspath(__file__))+'/'
for f in ('turn.c','turn.h'): shutil.copy(HERE+f,D+f)
def sub(f,*pairs):
    s=open(D+f).read()
    for o,n in pairs:
        assert s.count(o)==1,(f,s.count(o),o[:70]); s=s.replace(o,n)
    open(D+f,'w').write(s)
sub('output-shield.h',('''gboolean            phoc_output_shield_is_raised ''','''void                phoc_output_shield_raise_picture             (PhocOutputShield *self,
                                                                  struct wlr_buffer *buffer,
                                                                  int                quarters);
gboolean            phoc_output_shield_hides_all                 (PhocOutputShield *self);
gboolean            phoc_output_shield_is_raised '''))
sub('output-shield.c',
('''  gulong              render_end_id;
};''','''  gulong              render_end_id;

  /* The last picture before the output was turned, shown instead of a black shield */
  struct wlr_texture *picture;
  gboolean            lowering;
  /* Its way to the new orientation, see turn.h; quarters is 0 when it only fades */
  int                 quarters;
  double              progress;
  gint64              last_step;
};

#define TURN_MS      360
#define TURN_STEP_MS 34 /* at most this far per picture: after a pause it goes on where it was */

static void stop_render (PhocOutputShield *self);'''),
('''  if (renderer)
    g_clear_signal_handler (&self->render_end_id, renderer);
}
''','''  if (renderer)
    g_clear_signal_handler (&self->render_end_id, renderer);

  self->lowering = FALSE;
  if (self->picture) {
    g_clear_pointer (&self->picture, wlr_texture_destroy);
    if (self->output)
      phoc_output_damage_whole (self->output);
  }
}
'''),
('''  phoc_bling_render (PHOC_BLING (self->color_rect), ctx);
  if (self->spinner)
''','''  /* Until the new picture is ready the old one stays, see below */
  if (self->picture && self->quarters && self->lowering && render_turn (self))
    return;

  if (self->picture) {
    struct wlr_output *wlr_output = self->output->wlr_output;
    float alpha = phoc_color_rect_get_alpha (self->color_rect);

    /* Both are in the panel's own pixels: the old picture stays exactly where it was */
    wlr_render_pass_add_texture (ctx->render_pass, &(struct wlr_render_texture_options) {
      .texture = self->picture,
      .dst_box = { .width = wlr_output->width, .height = wlr_output->height },
      .alpha = &alpha,
      .clip = ctx->damage,
      .filter_mode = WLR_SCALE_FILTER_NEAREST,
    });
    if (self->lowering)
      phoc_output_damage_whole (self->output);
    return;
  }

  phoc_bling_render (PHOC_BLING (self->color_rect), ctx);
  if (self->spinner)
'''),
('''static void
on_render (PhocOutputShield *self, PhocRenderContext *ctx)
{
  if (self->output == NULL || self->output != ctx->output)
    return;
''','''/* One step from the old picture to the new one, which is already drawn. Returns FALSE if this can't be done, then the old picture only fades. */
static gboolean
render_turn (PhocOutputShield *self)
{
  static double slow;
  struct wlr_output *wlr_output = self->output->wlr_output;
  struct wlr_gles2_texture_attribs attribs;
  gint64 now = g_get_monotonic_time ();
  gboolean fresh = !self->last_step;

  if (slow == 0) {
    const char *env = g_getenv ("PHOC_TURN_SLOW"); /* for looking at it closely: how many times slower */
    slow = env ? CLAMP (g_ascii_strtod (env, NULL), 1, 100) : 1;
  }

  if (!wlr_texture_is_gles2 (self->picture))
    goto no;
  wlr_gles2_texture_get_attribs (self->picture, &attribs);
  if (attribs.target != GL_TEXTURE_2D)
    goto no;

  self->progress += (fresh ? 16 : MIN ((now - self->last_step) / 1000.0, TURN_STEP_MS)) / (TURN_MS * slow);
  self->last_step = now;
  if (self->progress >= 1.0) {
    /* There: from now on the new picture is alone */
    stop_render (self);
    return TRUE;
  }
  if (!turn_draw (attribs.tex, wlr_output->width, wlr_output->height, self->quarters, self->progress, fresh))
    goto no;
  phoc_output_damage_whole (self->output);
  return TRUE;

 no:
  self->quarters = 0;
  phoc_color_rect_set_alpha (self->color_rect, 1.0f);
  phoc_timed_animation_play (self->animation);
  return FALSE;
}


static void
on_render (PhocOutputShield *self, PhocRenderContext *ctx)
{
  static gboolean prepared;

  if (self->output == NULL || self->output != ctx->output)
    return;

  /* The first cover after the start is black: a good moment to get the turning animation ready */
  if (!prepared) {
    prepared = TRUE;
    if (wlr_renderer_is_gles2 (self->output->wlr_output->renderer))
      turn_prepare (self->output->wlr_output->width, self->output->wlr_output->height);
  }
'''),
('''  wlr_output_layout_get_box (desktop->layout, output, &output_box);

  phoc_color_rect_set_box''','''  wlr_output_layout_get_box (desktop->layout, output, &output_box);
  /* The box is in whole logical pixels, rounded down: with a scale like 3.5 it can end before the panel does */
  output_box.width++;
  output_box.height++;

  phoc_color_rect_set_box'''),
('''  phoc_timed_animation_skip (self->animation);

  phoc_color_rect_set_alpha (self->color_rect, 1.0f);
''','''  phoc_timed_animation_skip (self->animation);
  g_clear_pointer (&self->picture, wlr_texture_destroy);
  self->lowering = FALSE;

  phoc_color_rect_set_alpha (self->color_rect, 1.0f);
'''),
('''  start_render (self, false);
  phoc_timed_animation_play (self->animation);
  g_clear_object (&self->spinner);
''','''  start_render (self, false);
  self->lowering = TRUE;
  g_clear_object (&self->spinner);
  if (self->picture)
    phoc_output_damage_whole (self->output);
  if (self->picture && self->quarters)
    /* render_turn () does the rest. By its alpha the shield is known as raised or not: another turn may come before this one ends. */
    phoc_color_rect_set_alpha (self->color_rect, 0.0f);
  else
    phoc_timed_animation_play (self->animation);
'''))
s=open(D+'output-shield.c').read()
i=s.index('phoc_output_shield_lower (PhocOutputShield *self)'); i=s.rindex('/**',0,i)
s=s[:i]+'''/**
 * phoc_output_shield_raise_picture:
 * @self: The output shield
 * @buffer: The picture to show
 * @quarters: How the picture has to turn: 1 = 90 degrees counterclockwise, 2 = 180, 3 = 90 clockwise, 0 = not at all
 *
 * Raises the output shield like [method@OutputShield.raise] but covers
 * the output with the given picture instead of black. The picture must
 * have the size of the output's mode. Falls back to black.
 */
void
phoc_output_shield_raise_picture (PhocOutputShield *self, struct wlr_buffer *buffer, int quarters)
{
  g_return_if_fail (PHOC_IS_OUTPUT_SHIELD (self));

  phoc_output_shield_raise (self, FALSE);
  self->picture = wlr_texture_from_buffer (self->output->wlr_output->renderer, buffer);
  self->quarters = self->picture ? quarters : 0;
  self->progress = 0;
  self->last_step = 0;
}


/**
 * phoc_output_shield_hides_all:
 * @self: The output shield
 *
 * Returns: %TRUE while nothing of what is below the shield can be seen
 */
gboolean
phoc_output_shield_hides_all (PhocOutputShield *self)
{
  g_assert (PHOC_IS_OUTPUT_SHIELD (self));

  return self->picture && self->render_end_id && !self->lowering;
}

'''+s[i:]
s=s.replace('  phoc_bling_unmap (PHOC_BLING (self->color_rect));','  phoc_bling_unmap (PHOC_BLING (self->color_rect));',1)
if '#include <wlr/render/wlr_texture.h>' not in s:
    k=s.index('#include',s.index('#include "output-shield.h"')+5); s=s[:k]+s[k:].split('\n',1)[0]+'\n\n#include "turn.h"\n\n#include <wlr/render/gles2.h>\n#include <wlr/render/pass.h>\n#include <wlr/render/wlr_texture.h>\n'+s[k:].split('\n',1)[1]
open(D+'output-shield.c','w').write(s)
sub('output.c',
('''  struct wlr_damage_ring damage_ring;
} PhocOutputPrivate;''','''  struct wlr_damage_ring damage_ring;

  struct wlr_buffer *last_buffer; /* the picture on the screen, when we drew it */
  enum wl_output_transform last_transform;
} PhocOutputPrivate;'''),
('''PHOC_TRACE_NO_INLINE static void
phoc_output_draw (PhocOutput *self)
''','''static void
keep_last_buffer (PhocOutput *self, struct wlr_buffer *buffer)
{
  PhocOutputPrivate *priv = phoc_output_get_instance_private (self);

  if (buffer) {
    wlr_buffer_lock (buffer);
    priv->last_transform = self->wlr_output->transform;
  }
  if (priv->last_buffer)
    wlr_buffer_unlock (priv->last_buffer);
  priv->last_buffer = buffer;
}


/* How the last picture has to turn to be upright now, see phoc_output_shield_raise_picture () */
static int
get_quarters (PhocOutput *self)
{
  PhocOutputPrivate *priv = phoc_output_get_instance_private (self);

  if (priv->last_transform >= WL_OUTPUT_TRANSFORM_FLIPPED || self->wlr_output->transform >= WL_OUTPUT_TRANSFORM_FLIPPED)
    return 0;
  return ((int) self->wlr_output->transform - (int) priv->last_transform) & 3;
}


/* Whether the last picture may be shown again for a moment: not while the screen is locked */
static gboolean
can_show_last_buffer (PhocOutput *self)
{
  PhocOutputPrivate *priv = phoc_output_get_instance_private (self);

  if (!priv->last_buffer ||
      priv->last_buffer->width != self->wlr_output->width ||
      priv->last_buffer->height != self->wlr_output->height)
    return FALSE;

  for (int i = ZWLR_LAYER_SHELL_V1_LAYER_TOP; i <= ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY; i++) {
    GQueue *surfaces = phoc_output_get_layer_surfaces_for_layer (self, i);

    for (GList *l = surfaces ? surfaces->head : NULL; l; l = l->next) {
      const char *name = phoc_layer_surface_get_namespace (PHOC_LAYER_SURFACE (l->data));

      if (name && g_str_has_prefix (name, "phosh lock"))
        return FALSE;
    }
  }
  return TRUE;
}


PHOC_TRACE_NO_INLINE static void
phoc_output_draw (PhocOutput *self)
'''),
('''  if (scanned_out)
    goto out;
''','''  if (scanned_out) {
    keep_last_buffer (self, NULL);
    goto out;
  }
'''),
('''  if (!wlr_output_commit_state (wlr_output, &pending))
    goto out;

 out:''','''  if (!wlr_output_commit_state (wlr_output, &pending))
    goto out;

  keep_last_buffer (self, buffer);

 out:'''),
('''  if (event->state->committed & (WLR_OUTPUT_STATE_MODE |
                                 WLR_OUTPUT_STATE_SCALE |
                                 WLR_OUTPUT_STATE_TRANSFORM)) {
    gboolean configure_sent;
''','''  /* What was shown before the screen went off must not come back */
  if (event->state->committed & WLR_OUTPUT_STATE_ENABLED)
    keep_last_buffer (self, NULL);

  if (event->state->committed & (WLR_OUTPUT_STATE_MODE |
                                 WLR_OUTPUT_STATE_SCALE |
                                 WLR_OUTPUT_STATE_TRANSFORM)) {
    gboolean configure_sent;
'''),
('''      phoc_output_raise_shield (self, FALSE);
      priv->modeset_shield = TRUE;''','''      if (can_show_last_buffer (self))
        phoc_output_shield_raise_picture (priv->shield, priv->last_buffer, get_quarters (self));
      else
        phoc_output_raise_shield (self, FALSE);
      priv->modeset_shield = TRUE;'''),
('''  g_clear_object (&priv->cutouts);
  g_clear_object (&priv->shield);

  G_OBJECT_CLASS (phoc_output_parent_class)->finalize (object);''','''  g_clear_object (&priv->cutouts);
  g_clear_object (&priv->shield);
  keep_last_buffer (self, NULL);

  G_OBJECT_CLASS (phoc_output_parent_class)->finalize (object);'''))
s=open(D+'output.c').read(); o='''/**
 * phoc_output_lower_shield:'''; assert s.count(o)==1
s=s.replace(o,'''/**
 * phoc_output_is_hidden:
 * @self: The output
 *
 * Returns: %TRUE while a picture covers the whole output, so that nothing below needs to be drawn
 */
gboolean
phoc_output_is_hidden (PhocOutput *self)
{
  PhocOutputPrivate *priv;

  g_assert (PHOC_IS_OUTPUT (self));
  priv = phoc_output_get_instance_private (self);

  return priv->shield && phoc_output_shield_hides_all (priv->shield);
}

'''+o); open(D+'output.c','w').write(s)
s=open(D+'output.h').read(); i=s.index('phoc_output_lower_shield'); i=s.rindex('\n',0,i)+1; s=s[:i]+'gboolean    phoc_output_is_hidden (PhocOutput *self);\n'+s[i:]; open(D+'output.h','w').write(s)
sub('render.c',('''  if (pixman_region32_empty (damage)) {
    g_signal_emit''','''  if (pixman_region32_empty (damage) || phoc_output_is_hidden (output)) {
    g_signal_emit'''))
sub('meson.build',('''  'output-shield.h',
''','''  'output-shield.h',
  'turn.c',
  'turn.h',
'''))
print('patched')
