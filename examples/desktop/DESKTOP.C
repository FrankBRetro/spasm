/* A small desktop: a background with an icon for each drive, and windows that show folders. The forms are DESK.FRM and LISTER.FRM.
   Copyright (c) 2026 Francis C Bullen. MIT licence. */
#include "FORMS.H"
#include <stdio.h>
#include <string.h>

/* a window with the files of a folder */
static void open_folder(const char *path)
{
    FORM *w = form_new(&frm_lister); CONTROL *files;
    if (!w) return;
    files = form_control(w, "files"); files_show(files, path); form_title(w, files_folder(files));
    toolbar_press(form_control(w, "bar"), 2, 1); form_show(w);
}
static void open_path(const char *path)
{
    if (file_is_folder(path)) open_folder(path);
    else if (!file_is_program(path)) app_say("Only programs can be started.");
    else if (!program_run(path, "")) app_say("The program could not be started.");
}
/* the files have changed: every window looks again */
static void refresh(void)
{
    FORM *w; CONTROL *files;
    for (w = form_next(NULL); w; w = form_next(w))
        if (w->win && (files = form_control(w, "files")) != NULL) files_refresh(files);
}

/* ---- the background ---- */
void desk_open(FORM *f, CONTROL *c)             /* an icon for each drive: a copy of the hidden one in the form */
{
    int i; char s[4]; CONTROL *d;
    for (i = 0; i < 26; i++) if (drive_there(i))
    {
        s[0] = 'A' + i; s[1] = ':'; s[2] = 0; d = icon_add(&desk_drive, s, -1, -1); if (!d) return;
        s[2] = '\\'; s[3] = 0; icon_set_note(d, s);
    }
}
void desk_drop(FORM *f, CONTROL *c)             /* files from a window: an icon for each */
{
    const char *p = drop_text(); char path[140]; CONTROL *d; int n, k = 0;
    while (*p)
    {
        n = strcspn(p, "\n"); if (n > 139) return; memcpy(path, p, n); path[n] = 0; p += n; if (*p) p++;
        if (icon_find(f, path)) continue;
        d = icon_add(&desk_item, "", f->x + 16 * k, f->y + 8 * k); k++; if (!d) return;
        icon_set_note(d, path); if (n > 3 && path[n-1] == '\\') path[n-1] = 0; ctl_set_text(d, file_name(path));
        icon_picture(d, file_is_folder(icon_note(d)) ? &pic_folder : file_is_program(path) ? &pic_program : &pic_file, NULL);
    }
}
void icon_open(FORM *f, CONTROL *c)
{
    open_path(icon_note(c));
}
void icon_drop(FORM *f, CONTROL *c)             /* onto a drive or a folder: copy */
{
    if (!file_is_folder(icon_note(c))) return;
    files_copy(drop_text(), icon_note(c)); refresh();
}
void trash_drop(FORM *f, CONTROL *c)
{
    CONTROL *i, *next;
    if (drop_from() && drop_from()->type == CT_ICON)            /* icons: only they go, not the files */
    {
        for (i = icon_next(f, NULL); i; i = next)
        {
            next = icon_next(f, i); if (icon_picked(i) && i->click == icon_open && strlen(icon_note(i)) > 3) icon_remove(i);
        }
        return;
    }
    if (!app_yes("Delete what you have dropped?")) return;
    if (files_delete(drop_text())) ctl_set(c, 1);
    refresh();
}

/* ---- the windows ---- */
void lister_open(FORM *f, CONTROL *c)
{
    char path[140];
    open_path(files_path(c, ctl_value(c), path));
}
void lister_change(FORM *f, CONTROL *c)
{
    form_title(f, *files_folder(c) ? files_folder(c) : "Disks");
}
void lister_pressed(FORM *f, CONTROL *c)
{
    CONTROL *files = form_control(f, "files"); char name[14], path[140];
    switch (ctl_value(c))
    {
    case 0: files_up(files); break;
    case 2: files_view(files, 0); break;
    case 3: files_view(files, 1); break;
    case 5:
        name[0] = 0; if (!app_ask("Name of the new folder:", name, 13) || !name[0]) return;
        sprintf(path, "%s%s", files_folder(files), name); if (!folder_make(path)) app_say("The folder could not be made."); refresh(); break;
    case 6:
        if (*files_picked(files) && app_yes("Delete what is picked?")) { files_delete(files_picked(files)); refresh(); } break;
    }
}
