#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <keybinder.h>
#include <glib-unix.h>
#include <stdbool.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include "../Pepe.h"

extern void initialize(const char *,void(*)(int,const char *));
extern void begin_session(bool,bool),samples(const float *,size_t),end_session(void);
extern float speech_level(void);
static GtkWidget *window,*button,*label,*language,*noise,*indicator;
static GtkStatusIcon *tray;
static GtkApplication *app;
static char *root,*config;
static gboolean ru,ready,processing,recording,smoke,hotkey,pendingToggle;
extern void update_pepekey(uint32_t,void(*)(int));
static int failure,available;
static gboolean checking,installing,manualCheck;
static GtkWidget *update,*quit;
static guint animation,smokeTimeout,source;
static GPid recorder;
static int audio_fd=-1;
static Motion motion;
static gint64 last;
static guint frames;
#define UI(r,e) (ru?r:e)
static void toggle(void);
static void finish(void);

static void status(const char *text){
 gtk_label_set_text(GTK_LABEL(label),text);
 gtk_status_icon_set_tooltip_text(tray,text);
}
static void controls(void){
 gtk_widget_set_sensitive(button,ready&&!processing&&!installing);
 gtk_widget_set_sensitive(update,!checking&&!recording&&!processing);
 gtk_widget_set_sensitive(quit,!installing);
 gtk_widget_set_sensitive(language,ready&&!processing&&!recording);
 gtk_widget_set_sensitive(noise,ready&&!processing&&!recording);
 gtk_button_set_label(GTK_BUTTON(button),recording?UI("Остановить","Stop recording"):UI("Начать диктовку","Start dictation"));
}
static void draw_indicator(cairo_t *cr,Motion state){
 cairo_set_operator(cr,CAIRO_OPERATOR_CLEAR);
 cairo_paint(cr);
 cairo_set_operator(cr,CAIRO_OPERATOR_OVER);
 cairo_push_group(cr);
 cairo_save(cr);
 cairo_translate(cr,0,5*(1-state.reveal));
 cairo_scale(cr,PEPE_WIDTH/842.,PEPE_HEIGHT/610.);
 cairo_translate(cr,0,-170);
 cairo_set_line_cap(cr,CAIRO_LINE_CAP_ROUND);
 cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
 paintPepe(cr,state.pose);
 cairo_restore(cr);
 cairo_pop_group_to_source(cr);
 cairo_paint_with_alpha(cr,state.reveal);
}

static gboolean paint(GtkWidget *widget,cairo_t *cr,gpointer data){
 draw_indicator(cr,motion);
 frames++;
 return FALSE;
}
// Verify actual pixels offscreen, independent of the X server's visual.
static gboolean test_indicator(void){
 cairo_surface_t *surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,PEPE_WIDTH,PEPE_HEIGHT);
 cairo_t *cr=cairo_create(surface);
 Motion state={.reveal=1};
 uint32_t checksums[2]={0};
 gboolean ok=TRUE;
 for(int i=0;i<2;i++){
  draw_indicator(cr,state);
  cairo_surface_flush(surface);
  if(cairo_status(cr)!=CAIRO_STATUS_SUCCESS){ok=FALSE;break;}
  unsigned char *pixels=cairo_image_surface_get_data(surface);
  int stride=cairo_image_surface_get_stride(surface);
  uint32_t *center=(uint32_t*)(pixels+stride*(PEPE_HEIGHT/2));
  if((center[PEPE_WIDTH/2]>>24)<240||*(uint32_t*)pixels)ok=FALSE;
  for(int y=0;y<PEPE_HEIGHT;y++){
   uint32_t *row=(uint32_t*)(pixels+stride*y);
   for(int x=0;x<PEPE_WIDTH;x++)checksums[i]=checksums[i]*31u+row[x];
  }
  for(int n=0;n<10;n++)advanceMotion(&state,1./30,.7,TRUE);
 }
 cairo_destroy(cr);
 cairo_surface_destroy(surface);
 return ok&&checksums[0]!=checksums[1];
}
static gboolean tick(gpointer data){
 gint64 now=g_get_monotonic_time();
 advanceMotion(&motion,(now-last)/1e6,recording?speech_level():0,recording);
 last=now;
 if(!recording&&!motion.reveal){gtk_widget_hide(indicator);animation=0;return G_SOURCE_REMOVE;}
 gtk_widget_queue_draw(indicator);
 return G_SOURCE_CONTINUE;
}
static void show_indicator(void){
 if(animation)g_source_remove(animation);
 gboolean animate=TRUE;
 g_object_get(gtk_settings_get_default(),"gtk-enable-animations",&animate,NULL);
 motion=newMotion(!animate);
 last=g_get_monotonic_time();
 GdkDisplay *display=gdk_display_get_default();
 GdkMonitor *monitor=gdk_display_get_primary_monitor(display);
 if(!monitor)monitor=gdk_display_get_monitor(display,0);
 GdkRectangle r;
 gdk_monitor_get_workarea(monitor,&r);
 gtk_window_move(GTK_WINDOW(indicator),r.x+(r.width-PEPE_WIDTH)/2,r.y+r.height-PEPE_HEIGHT-24);
 gtk_widget_show(indicator);
 GdkWindow *gw=gtk_widget_get_window(indicator);
 if(gw)gdk_window_set_pass_through(gw,TRUE);
 animation=g_timeout_add(animate?33:100,tick,NULL);
}

static void packet(const unsigned char *p,size_t n){
 float buf[640];
 for(size_t i=0;i<n/2;i++)buf[i]=(int16_t)(p[i*2]|p[i*2+1]<<8)/32768.f;
 if(n>=2)samples(buf,n/2);
}
static unsigned char chunk[1280];
static size_t used;
static gboolean read_audio(gint fd,GIOCondition cond,gpointer data){
 ssize_t n=read(fd,chunk+used,sizeof chunk-used);
 if(n<0&&(errno==EAGAIN||errno==EINTR))return G_SOURCE_CONTINUE;
 if(n<=0){source=0;return G_SOURCE_REMOVE;}
 used+=n;
 if(used==sizeof chunk){packet(chunk,used);used=0;}
 return G_SOURCE_CONTINUE;
}
static gboolean timeout(gpointer data){
 smokeTimeout=0;
 if(recording)finish();
 return G_SOURCE_REMOVE;
}
static void finish(void){
 if(!recording)return;
 recording=FALSE;processing=TRUE;
 if(smokeTimeout){g_source_remove(smokeTimeout);smokeTimeout=0;}
 if(recorder)kill(recorder,SIGTERM);
 controls();status(UI("Распознаю…","Transcribing…"));
}
static gboolean audioError;
static void recorder_done(GPid pid,gint code,gpointer data){
 audioError=recording;
 recorder=0;
 if(recording)finish();
 if(source)g_source_remove(source);
 source=0;
 while(read_audio(audio_fd,0,NULL)){}
 close(audio_fd);audio_fd=-1;
 if(used)packet(chunk,used);
 g_spawn_close_pid(pid);
 end_session();
}
static void toggle(void){
 if(installing)return;
 if(!ready||processing)return;
 if(recording){finish();return;}
 char *args[]={"parec","--raw","--format=s16le","--rate=16000","--channels=1","--latency-msec=40",NULL};
 if(!g_spawn_async_with_pipes(NULL,args,NULL,G_SPAWN_SEARCH_PATH|G_SPAWN_DO_NOT_REAP_CHILD,
                             NULL,NULL,&recorder,NULL,&audio_fd,NULL,NULL)){
  status(UI("Установите pulseaudio-utils","Install pulseaudio-utils"));
  if(smoke){failure=4;g_application_quit(G_APPLICATION(app));}
  return;
 }
 gboolean english=gtk_combo_box_get_active(GTK_COMBO_BOX(language))==1;
 gboolean filter=gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(noise));
 if(!smoke){
  char options[]={'0'+english,'0'+filter,0};
  g_file_set_contents(config,options,-1,NULL);
 }
 used=0;recording=TRUE;audioError=FALSE;
 begin_session(english,filter);
 source=g_unix_fd_add(audio_fd,G_IO_IN|G_IO_HUP|G_IO_ERR,read_audio,NULL);
 g_child_watch_add(recorder,recorder_done,NULL);
 show_indicator();controls();status(UI("Слушаю…","Listening…"));
 if(smoke)smokeTimeout=g_timeout_add(6500,timeout,NULL);
 if(smoke){g_print("LISTENING\n");fflush(stdout);}
}
typedef struct {int code;char *text;} Result;
static gboolean receive(gpointer data){
 Result *msg=data;
 if(msg->code<0){
  ready=FALSE;failure=2;status(UI("Ошибка модели","Model error"));
  if(recording)finish();
  if(smoke)g_application_quit(G_APPLICATION(app));
 }else if(!msg->code){
  ready=TRUE;status(hotkey?"Ctrl + Alt + Space":UI("Готово","Ready"));
  if(smoke||pendingToggle){pendingToggle=FALSE;toggle();}
 }else{
  processing=FALSE;
  if(smoke){
   g_print("Final: %s (%u frames)\n",msg->text,frames);
   if(!frames||audioError||!*msg->text)failure=5;
   g_application_quit(G_APPLICATION(app));
  }else if(audioError)status(UI("Проверьте микрофон","Check microphone access"));
  else if(*msg->text){
   GtkClipboard *clip=gtk_clipboard_get(GDK_SELECTION_CLIPBOARD);
   gtk_clipboard_set_text(clip,msg->text,-1);
   status(UI("Скопировано в буфер","Copied to clipboard"));
  }else status(UI("Речь не распознана","No speech detected"));
 }
 controls();g_free(msg->text);g_free(msg);
 return G_SOURCE_REMOVE;
}
static void report(int code,const char *text){
 if(code==2||code==3)return;
 Result *r=g_new(Result,1);
 r->code=code;r->text=g_strdup(text);
 g_idle_add(receive,r);
}
static void shortcut(const char *key,gpointer data){toggle();}
static gboolean update_done(gpointer data){
 int code=GPOINTER_TO_INT(data);
 if(code==-2){g_application_quit(G_APPLICATION(app));return G_SOURCE_REMOVE;}
 checking=installing=FALSE;
 available=code;
 char *title=code>0?g_strdup_printf(UI("Обновить до %d.%d.%d и перезапустить","Update to %d.%d.%d and restart"),code>>16,(code>>8)&255,code&255):
   g_strdup(UI("Проверить обновления","Check for updates"));
 gtk_button_set_label(GTK_BUTTON(update),title);
 g_free(title);
 if(manualCheck&&!recording&&!processing)
   status(code<0?UI("Сбой обновления. Повторите позже.","Update failed. Try again later."):
     code?UI("Доступна новая версия","Update available"):UI("Установлена последняя версия","Up to date"));
 controls();
 return G_SOURCE_REMOVE;
}
static void update_report(int code){g_idle_add(update_done,GINT_TO_POINTER(code));}
static gboolean check_updates(gpointer manual){
 if(!checking&&!recording&&!processing&&!smoke){
  checking=TRUE;
  manualCheck=manual!=NULL;
  installing=manualCheck&&available>0;
  gtk_button_set_label(GTK_BUTTON(update),installing?UI("Устанавливаю…","Installing…"):UI("Проверяю…","Checking…"));
  controls();
  update_pepekey(installing?available:0,update_report);
 }
 return G_SOURCE_CONTINUE;
}
static void update_click(GtkButton *widget,gpointer data){check_updates(widget);}
static gboolean close_window(GtkWidget *w,GdkEvent *event,gpointer data){
 if(installing)return TRUE;
 if(gtk_status_icon_is_embedded(tray))gtk_widget_hide(w);
 else g_application_quit(G_APPLICATION(app));
 return TRUE;
}
static void activate(GtkApplication *application,gpointer unused){
 if(window){gtk_window_present(GTK_WINDOW(window));return;}
 window=gtk_application_window_new(application);
 gtk_window_set_title(GTK_WINDOW(window),"PepeKey");
 gtk_window_set_resizable(GTK_WINDOW(window),FALSE);
 gtk_container_set_border_width(GTK_CONTAINER(window),18);
 char *icon=g_build_filename(root,"pepekey.png",NULL);
 gtk_window_set_icon_from_file(GTK_WINDOW(window),icon,NULL);
 tray=gtk_status_icon_new_from_file(icon);
 g_free(icon);
 g_signal_connect_swapped(tray,"activate",G_CALLBACK(gtk_window_present),window);
 g_signal_connect(window,"delete-event",G_CALLBACK(close_window),NULL);
 GtkWidget *box=gtk_box_new(GTK_ORIENTATION_VERTICAL,10);
 gtk_container_add(GTK_CONTAINER(window),box);
 gtk_widget_set_size_request(box,245,-1);
 label=gtk_label_new(UI("Загрузка модели…","Loading model…"));
 button=gtk_button_new();
 gtk_style_context_add_class(gtk_widget_get_style_context(button),GTK_STYLE_CLASS_SUGGESTED_ACTION);
 g_signal_connect_swapped(button,"clicked",G_CALLBACK(toggle),NULL);
 language=gtk_combo_box_text_new();
 gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(language),"Русский");
 gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(language),"English");
 noise=gtk_check_button_new_with_label(UI("Фокус на голосе","Voice focus"));
 char *pref=NULL;gsize size=0;
 g_file_get_contents(config,&pref,&size,NULL);
 gtk_combo_box_set_active(GTK_COMBO_BOX(language),smoke?1:size==2?pref[0]=='1':!ru);
 gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(noise),smoke||size!=2||pref[1]=='1');
 g_free(pref);
 GtkWidget *hint=gtk_label_new(UI("Результат → буфер обмена","Output → clipboard"));
 update=gtk_button_new_with_label(UI("Проверить обновления","Check for updates"));
 g_signal_connect(update,"clicked",G_CALLBACK(update_click),NULL);
 quit=gtk_button_new_with_label(UI("Выйти","Quit"));
 g_signal_connect_swapped(quit,"clicked",G_CALLBACK(g_application_quit),app);
 GtkWidget *items[]={label,button,language,noise,hint,update,quit};
 for(size_t i=0;i<G_N_ELEMENTS(items);i++)gtk_box_pack_start(GTK_BOX(box),items[i],FALSE,FALSE,0);
 controls();
 gtk_widget_show_all(window);
 indicator=gtk_window_new(GTK_WINDOW_POPUP);
 gtk_window_set_accept_focus(GTK_WINDOW(indicator),FALSE);
 gtk_window_set_keep_above(GTK_WINDOW(indicator),TRUE);
 gtk_widget_set_size_request(indicator,PEPE_WIDTH,PEPE_HEIGHT);
 gtk_widget_set_app_paintable(indicator,TRUE);
 GdkVisual *visual=gdk_screen_get_rgba_visual(gtk_widget_get_screen(indicator));
 if(visual)gtk_widget_set_visual(indicator,visual);
 g_signal_connect(indicator,"draw",G_CALLBACK(paint),NULL);
 if(GDK_IS_X11_DISPLAY(gdk_display_get_default())){
  keybinder_init();hotkey=keybinder_bind("<Control><Alt>space",shortcut,NULL);
 }
 char *models=g_build_filename(root,"models",NULL);
 initialize(models,report);
 if(!smoke){check_updates(NULL);g_timeout_add_seconds(86400,check_updates,NULL);}
 g_free(models);
}
// Desktop shortcuts can call pepekey --toggle even on a Wayland session.
static int command_line(GApplication *application,GApplicationCommandLine *cmd,gpointer data){
 gboolean requested=g_variant_dict_contains(g_application_command_line_get_options_dict(cmd),"toggle");
 if(!window||!requested)g_application_activate(application);
 if(requested){
  if(ready)toggle();
  else if(!failure)pendingToggle=!pendingToggle;
 }
 return 0;
}
int main(int argc,char **argv){
 smoke=argc==2&&!strcmp(argv[1],"--smoke-test");
 if(smoke&&!test_indicator())return 7;
 if(smoke&&(!g_getenv("PULSE_SOURCE")||!g_str_has_suffix(g_getenv("PULSE_SOURCE"),".monitor")))return 6;
 char *exe=g_file_read_link("/proc/self/exe",NULL);
 if(!exe)return 1;
 root=g_path_get_dirname(exe);g_free(exe);
 config=g_build_filename(g_get_user_config_dir(),"pepekey.conf",NULL);
 ru=g_str_has_prefix(g_get_language_names()[0],"ru");
 app=gtk_application_new("dev.viamind.PepeKey",smoke?G_APPLICATION_NON_UNIQUE:G_APPLICATION_HANDLES_COMMAND_LINE);
 g_application_add_main_option(G_APPLICATION(app),"toggle",0,G_OPTION_FLAG_NONE,G_OPTION_ARG_NONE,"Start or stop dictation",NULL);
 g_signal_connect(app,"command-line",G_CALLBACK(command_line),NULL);
 g_signal_connect(app,"activate",G_CALLBACK(activate),NULL);
 int rc=g_application_run(G_APPLICATION(app),smoke?1:argc,argv);
 if(recorder)kill(recorder,SIGTERM);
 g_object_unref(app);
 return failure?failure:rc;
}
