#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#define current_dir _getcwd
#define make_dir(p) _mkdir(p)
#else
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#define current_dir getcwd
#define make_dir(p) mkdir(p, 0755)
#endif

#define ROOT_DIR "timemachine"
#define HIST_DIR "timemachine/historique"
#define DATA_FILE "timemachine/index.dat"
#define MAX_FILES 10
#define MAX_MOMENTS 30
#define MAX_SIZE 1048576L   /* 1 MB per file */
#define NAME_LEN 260

struct BoardFile {
    char name[NAME_LEN];
    char *data;
    long size;
};

struct Moment {
    char id[10];
    char date[30];
    char message[100];
    int file_count;
    struct BoardFile files[MAX_FILES];
};

struct Machine {
    char tracked[MAX_FILES][NAME_LEN];
    int tracked_count;
    struct Moment moments[MAX_MOMENTS];
    int moment_count;
};

struct Machine machine;


void set_color(int c) {
#ifdef _WIN32
    SetConsoleTextAttribute(GetStdHandle(STD_OUTPUT_HANDLE), c);
#endif
}

void show_message(int color, char *text) {
    set_color(color);
    printf("  %s\n", text);
    set_color(7);
}

void ask(char *question, char *answer, int length) {
    printf("  %s", question);
    fflush(stdout);
    if (fgets(answer, length, stdin) == NULL) strcpy(answer, "0");
    answer[strcspn(answer, "\r\n")] = '\0';
}

void clean_name(char *s) {
    int start = 0, end = strlen(s);
    while (s[start] == ' ' || s[start] == '"') start++;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '"')) end--;
    memmove(s, s + start, end - start);
    s[end - start] = '\0';
}

int read_file(char *name, struct BoardFile *x) {
    FILE *f;
    long size;
    f = fopen(name, "rb");
    if (f == NULL) return 0;
    fseek(f, 0, SEEK_END);
    size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 0 || size > MAX_SIZE) { fclose(f); return -1; }
    x->data = (char *)malloc(size + 1);
    if (x->data == NULL) { fclose(f); return -2; }
    x->size = fread(x->data, 1, size, f);
    fclose(f);
    strncpy(x->name, name, NAME_LEN - 1);
    x->name[NAME_LEN - 1] = '\0';
    return 1;
}

int same_file(struct BoardFile *a, struct BoardFile *b) {
    return a->size == b->size && memcmp(a->data, b->data, a->size) == 0;
}

/*  stockage */

void clear_machine(void) {
    int i, j;
    for (i = 0; i < MAX_MOMENTS; i++)
        for (j = 0; j < MAX_FILES; j++)
            free(machine.moments[i].files[j].data);
    memset(&machine, 0, sizeof(machine));
}

char *base_name(char *name) {
    char *p, *b = name;
    for (p = name; *p != '\0'; p++)
        if (*p == '/' || *p == '\\' || *p == ':') b = p + 1;
    return b;
}

void file_dir(char *out, char *name) {
    sprintf(out, "%s/%s", HIST_DIR, base_name(name));
}

void version_path(char *out, struct Moment *m, struct BoardFile *x) {
    sprintf(out, "%s/%s/%s_%s", HIST_DIR, base_name(x->name), m->id, base_name(x->name));
}

void make_folders(void) {
    make_dir(ROOT_DIR);
    make_dir(HIST_DIR);
}

int block(FILE *f, void *p, size_t n, int saving) {
    if (n == 0) return 1;
    return (saving ? fwrite(p, 1, n, f) : fread(p, 1, n, f)) == n;
}

int transfer(FILE *f, int saving) {
    int i, j;
    struct Moment *m;
    struct BoardFile *x;
    if (!block(f, machine.tracked, sizeof(machine.tracked), saving)) return 0;
    if (!block(f, &machine.tracked_count, sizeof(int), saving)) return 0;
    if (!block(f, &machine.moment_count, sizeof(int), saving)) return 0;
    if (machine.moment_count < 0 || machine.moment_count > MAX_MOMENTS) return 0;
    for (i = 0; i < machine.moment_count; i++) {
        m = &machine.moments[i];
        if (!block(f, m->id, sizeof(m->id), saving)) return 0;
        if (!block(f, m->date, sizeof(m->date), saving)) return 0;
        if (!block(f, m->message, sizeof(m->message), saving)) return 0;
        m->id[sizeof(m->id) - 1] = '\0';
        if (!block(f, &m->file_count, sizeof(int), saving)) return 0;
        if (m->file_count < 0 || m->file_count > MAX_FILES) return 0;
        for (j = 0; j < m->file_count; j++) {
            x = &m->files[j];
            if (!block(f, x->name, NAME_LEN, saving)) return 0;
            x->name[NAME_LEN - 1] = '\0';
            if (!block(f, &x->size, sizeof(long), saving)) return 0;
            if (x->size < 0 || x->size > MAX_SIZE) return 0;
        }
    }
    return 1;
}

int write_versions(void) {
    int i, j;
    char dir[600], path[600];
    FILE *f;
    struct Moment *m;
    struct BoardFile *x;
    for (i = 0; i < machine.moment_count; i++) {
        m = &machine.moments[i];
        for (j = 0; j < m->file_count; j++) {
            x = &m->files[j];
            file_dir(dir, x->name);
            make_dir(dir);
            version_path(path, m, x);
            f = fopen(path, "rb");
            if (f != NULL) { fclose(f); continue; }
            f = fopen(path, "wb");
            if (f == NULL) return 0;
            if (x->size > 0 && fwrite(x->data, 1, x->size, f) != (size_t)x->size) {
                fclose(f);
                return 0;
            }
            if (fclose(f) != 0) return 0;
        }
    }
    return 1;
}

int read_versions(void) {
    int i, j;
    char path[600];
    FILE *f;
    struct Moment *m;
    struct BoardFile *x;
    for (i = 0; i < machine.moment_count; i++) {
        m = &machine.moments[i];
        for (j = 0; j < m->file_count; j++) {
            x = &m->files[j];
            version_path(path, m, x);
            f = fopen(path, "rb");
            if (f == NULL) return 0;
            x->data = (char *)malloc(x->size + 1);
            if (x->data == NULL) { fclose(f); return 0; }
            if (fread(x->data, 1, x->size, f) != (size_t)x->size) {
                fclose(f);
                return 0;
            }
            fclose(f);
        }
    }
    return 1;
}

int save_machine(void) {
    FILE *f;
    int ok;
    make_folders();
    f = fopen(DATA_FILE, "wb");
    if (f == NULL) { show_message(12, "Cannot save."); return 0; }
    ok = transfer(f, 1);
    if (fclose(f) != 0) ok = 0;
    if (ok) ok = write_versions();
    if (!ok) show_message(12, "Cannot save.");
    return ok;
}

int read_machine(void) {
    FILE *f;
    int ok;
    clear_machine();
    f = fopen(DATA_FILE, "rb");
    if (f == NULL) return 0;
    ok = transfer(f, 0);
    fclose(f);
    if (ok) ok = read_versions();
    if (!ok) { clear_machine(); return -1; }
    return 1;
}

int load_machine(void) {
    int r = read_machine();
    if (r == 0) show_message(12, "Time machine is off. Choose start first.");
    if (r == -1) show_message(12, "timemachine folder is damaged.");
    return r == 1;
}

/*commands*/

void start(void) {
    FILE *f = fopen(DATA_FILE, "rb");
    if (f != NULL) {
        fclose(f);
        show_message(14, "Time machine is already on.");
        return;
    }
    make_folders();
    clear_machine();
    if (save_machine()) show_message(10, "Time machine is ready!");
}

void explain(char *name, int code) {
    char folder[1024];
    set_color(12);
    if (code == -1) printf("  %s is bigger than 1 MB.\n", name);
    else if (code == -2) printf("  Not enough memory for %s.\n", name);
    else {
        printf("  File not found: %s\n", name);
        set_color(14);
        if (current_dir(folder, sizeof(folder)) != NULL)
            printf("  I am looking in: %s\n", folder);
        printf("  Put the file there (with its extension) or type the full path.\n");
        printf("  Files in this folder:\n");
        set_color(7);
        fflush(stdout);
#ifdef _WIN32
        system("dir /b /a-d");
#else
        system("ls -p | grep -v /");
#endif
    }
    set_color(7);
}

void add(char *name) {
    int i, code;
    char dir[600];
    struct BoardFile x;
    if (!load_machine()) return;
    clean_name(name);
    if (name[0] == '\0' || strlen(name) >= NAME_LEN) {
        show_message(12, "Type a file name.");
        return;
    }
    code = read_file(name, &x);
    if (code != 1) { explain(name, code); return; }
    free(x.data);
    for (i = 0; i < machine.tracked_count; i++) {
        if (strcmp(machine.tracked[i], name) == 0) {
            show_message(14, "File already added.");
            return;
        }
        if (strcmp(base_name(machine.tracked[i]), base_name(name)) == 0) {
            show_message(12, "Another file with the same name is already added.");
            return;
        }
    }
    if (machine.tracked_count >= MAX_FILES) {
        show_message(12, "Too many files (10).");
        return;
    }
    strcpy(machine.tracked[machine.tracked_count++], name);
    if (save_machine()) {
        file_dir(dir, name);
        make_dir(dir);        
        show_message(10, "File is on board!");
    }
}

void save_moment(char *message) {
    int i, changed, code;
    long j;
    unsigned int hash;
    time_t now;
    struct Moment *m, *last;

    if (!load_machine()) return;
    if (machine.moment_count == MAX_MOMENTS) {
        show_message(12, "Memory is full (30 moments).");
        return;
    }
    m = &machine.moments[machine.moment_count];
    for (i = 0; i < machine.tracked_count; i++) {
        code = read_file(machine.tracked[i], &m->files[m->file_count]);
        if (code == 1) m->file_count++;
        else printf("  Warning: %s was not saved\n", machine.tracked[i]);
    }
    if (m->file_count == 0) {
        show_message(12, "Nothing to save. Add a file first.");
        return;
    }
    changed = 1;
    if (machine.moment_count > 0) {
        last = &machine.moments[machine.moment_count - 1];
        if (last->file_count == m->file_count) {
            changed = 0;
            for (i = 0; i < m->file_count; i++)
                if (strcmp(m->files[i].name, last->files[i].name) != 0 ||
                    !same_file(&m->files[i], &last->files[i])) changed = 1;
        }
    }
    if (!changed) {
        show_message(14, "Nothing changed since last save.");
        return;
    }
    now = time(NULL);
    hash = (unsigned int)now;
    for (i = 0; message[i] != '\0'; i++) hash = hash * 31 + message[i];
    for (i = 0; i < m->file_count; i++)
        for (j = 0; j < m->files[i].size; j++)
            hash = hash * 31 + m->files[i].data[j];
    sprintf(m->id, "%07x", hash % 0x10000000);
    strftime(m->date, sizeof(m->date), "%d/%m/%Y %H:%M", localtime(&now));
    strncpy(m->message, message, 99);
    machine.moment_count++;
    if (!save_machine()) return;
    set_color(14);
    printf("  [%s] ", m->id);
    set_color(7);
    printf("%s\n", m->message);
}

void past(void) {
    int i;
    if (!load_machine()) return;
    if (machine.moment_count == 0) show_message(14, "No saved moments yet.");
    for (i = machine.moment_count - 1; i >= 0; i--) {
        set_color(14);
        printf("  (O) #%d  %s", i + 1, machine.moments[i].id);
        set_color(7);
        printf("  %s\n   |  %s\n   |\n", machine.moments[i].date, machine.moments[i].message);
    }
}

void check(void) {
    int i, j, found;
    struct BoardFile x;
    struct Moment *last;
    if (!load_machine()) return;
    if (machine.tracked_count == 0) show_message(14, "No files added yet.");
    for (i = 0; i < machine.tracked_count; i++) {
        if (read_file(machine.tracked[i], &x) != 1) {
            printf("  missing / too big :  %s\n", machine.tracked[i]);
            continue;
        }
        found = 0;
        if (machine.moment_count > 0) {
            last = &machine.moments[machine.moment_count - 1];
            for (j = 0; j < last->file_count; j++)
                if (strcmp(last->files[j].name, x.name) == 0) {
                    found = 1;
                    printf("  %s :  %s\n", same_file(&x, &last->files[j]) ? "unchanged" : "modified ", x.name);
                }
        }
        if (!found) printf("  new       :  %s\n", x.name);
        free(x.data);
    }
}

int is_saved(struct BoardFile *x) {
    int i, j;
    for (i = 0; i < machine.moment_count; i++)
        for (j = 0; j < machine.moments[i].file_count; j++)
            if (strcmp(machine.moments[i].files[j].name, x->name) == 0 &&
                same_file(x, &machine.moments[i].files[j])) return 1;
    return 0;
}

void warp(void) {          
    int i;
    set_color(11);
    printf("\n  WARP ");
    for (i = 0; i < 36; i++) {
        set_color(i < 12 ? 8 : (i < 24 ? 11 : 15));
        printf("%c", i < 12 ? '.' : (i < 24 ? '-' : '='));
        fflush(stdout);
#ifdef _WIN32
        Sleep(35);
#endif
    }
    printf("> *\n");
    set_color(7);
}

void restore(struct Moment *m) {
    int i;
    FILE *f;
    for (i = 0; i < m->file_count; i++) {
        f = fopen(m->files[i].name, "wb");
        if (f == NULL) { show_message(12, "Cannot write file."); return; }
        fwrite(m->files[i].data, 1, m->files[i].size, f);
        fclose(f);
    }
    show_message(10, "You travelled back in time!");
}

void travel(char *id) {
    int i, k, code, safe;
    struct BoardFile x;
    if (!load_machine()) return;
    for (i = 0; i < machine.moment_count; i++) {
        if (strcmp(machine.moments[i].id, id) != 0 && !(strlen(id) < 3 && atoi(id) == i + 1)) continue;

        for (k = 0; k < machine.moments[i].file_count; k++) {
            code = read_file(machine.moments[i].files[k].name, &x);
            if (code == 0) continue;
            safe = 0;
            if (code == 1) { safe = is_saved(&x); free(x.data); }
            if (!safe) {
                show_message(12, "Unsaved changes! Use save or back first.");
                return;
            }
        }
        warp();
        restore(&machine.moments[i]);
        return;
    }
    show_message(12, "This moment does not exist.");
}

void back(void) {
    char answer[20];
    if (!load_machine()) return;
    if (machine.moment_count == 0) { show_message(12, "No saved moments yet."); return; }
    ask("New changes will be lost. Sure? (y/n): ", answer, sizeof(answer));
    if (answer[0] == 'y') restore(&machine.moments[machine.moment_count - 1]);
}

/*  web page  */

void html_text(FILE *f, char *s) {
    for (; *s != '\0'; s++) {
        if (*s == '<') fputs("&lt;", f);
        else if (*s == '&') fputs("&amp;", f);
        else fputc(*s, f);
    }
}

void map(void) {
    int i, j;
    FILE *f;
    if (!load_machine()) return;
    f = fopen("graph.html", "w");
    if (f == NULL) { show_message(12, "Cannot create graph.html."); return; }
    fputs("<!DOCTYPE html><meta charset='windows-1252'><meta name='viewport' content='width=device-width'><title>Time Machine</title><style>"
          "body{margin:0;font-family:Segoe UI,Arial;color:#eef;background:#05041a;overflow-x:hidden}"
          "#sky{position:fixed;top:0;left:0;z-index:-1}"
          "header{text-align:center;padding:40px 16px}h1{margin:0;font-size:54px;text-shadow:0 1px #8b7cf6,0 2px #7c6be0,0 3px #6a5acd,0 4px #5546b0,0 5px #41358c,0 12px 24px #000}", f);
    fputs(".planet{width:130px;height:130px;margin:0 auto 34px;border-radius:50%;position:relative;transform-style:preserve-3d;background:radial-gradient(circle at 30% 30%,#ffd9a0,#e0607e 45%,#3b1760 80%);box-shadow:0 0 50px #e0607e88;animation:float 6s ease-in-out infinite}"
          ".planet:after{content:'';position:absolute;left:-45px;top:-45px;width:214px;height:214px;border:6px double #9fe8ffcc;border-radius:50%;transform:rotateX(74deg) rotateY(-12deg)}"
          "@keyframes float{50%{transform:translateY(-14px)}}"
          "main{max-width:640px;margin:auto;padding:0 20px 60px;perspective:900px}", f);
    fputs(".k{margin-bottom:28px;padding:20px;border-radius:18px;background:linear-gradient(135deg,#221d5ce8,#0d0b2ee8);border:1px solid #7d74e8;box-shadow:8px 10px 0 #2b2378,0 24px 40px #000a;transition:transform .15s}"
          ".k:nth-child(odd){transform:rotateY(5deg)}.k:nth-child(even){transform:rotateY(-5deg)}"
          "code{color:#ffd27a;font-size:18px}small{float:right;color:#aab}"
          "span{display:inline-block;background:#3a3190;border-radius:20px;padding:4px 12px;margin:3px}"
          "em{background:#14b8a6;color:#021;border-radius:20px;padding:2px 10px;margin-left:10px;font-style:normal}"
          "@media(prefers-reduced-motion:reduce){.planet{animation:none}}</style>", f);
    fprintf(f, "<canvas id='sky'></canvas><header><div class='planet'></div><h1>Time Machine</h1><p>Saved moments: %d. Files on board: %d.</p></header><main>",
            machine.moment_count, machine.tracked_count);
    if (machine.moment_count == 0) fputs("<div class='k'>No saved moments yet. Choose save in the machine.</div>", f);
    for (i = machine.moment_count - 1; i >= 0; i--) {
        fprintf(f, "<div class='k'><code>Moment #%d: %s</code>", i + 1, machine.moments[i].id);
        if (i == machine.moment_count - 1) fputs("<em>Latest</em>", f);
        fprintf(f, "<small>%s</small><h3>", machine.moments[i].date);
        html_text(f, machine.moments[i].message);
        fputs("</h3>", f);
        for (j = 0; j < machine.moments[i].file_count; j++) {
            fputs("<span>", f);
            html_text(f, machine.moments[i].files[j].name);
            fputs("</span>", f);
        }
        fputs("</div>", f);
    }

    fputs("</main><script>var c=document.getElementById('sky'),g=c.getContext('2d'),s=[],i,"
          "still=matchMedia('(prefers-reduced-motion:reduce)').matches;"
          "function size(){c.width=innerWidth;c.height=innerHeight}size();onresize=size;"
          "for(i=0;i<350;i++)s.push({x:Math.random()*2-1,y:Math.random()*2-1,z:Math.random()});"
          "function draw(){g.clearRect(0,0,c.width,c.height);s.forEach(function(p){if(!still)p.z-=.002;if(p.z<.05)p.z=1;"
          "var x=c.width/2+p.x/p.z*c.width/2,y=c.height/2+p.y/p.z*c.height/2,r=(1-p.z)*2.2;"
          "g.fillStyle='#fff';g.fillRect(x,y,r,r)});if(!still)requestAnimationFrame(draw)}draw();", f);
    fputs("[].forEach.call(document.querySelectorAll('.k'),function(k){"
          "k.onmousemove=function(e){var b=k.getBoundingClientRect();k.style.transform='rotateY('+((e.clientX-b.left)/b.width-.5)*14+'deg) rotateX('+(.5-(e.clientY-b.top)/b.height)*14+'deg) translateZ(25px)'};"
          "k.onmouseleave=function(){k.style.transform=''}});</script>", f);
    fclose(f);
    show_message(10, "Space map created (graph.html).");
#ifdef _WIN32
    system("start graph.html");
#endif
}

/* interface */

#ifdef _WIN32          
#define TL "\xC9"
#define TR "\xBB"
#define BL "\xC8"
#define BR "\xBC"
#define HL "\xCD"
#define VL "\xBA"
#define SHADE "\xB1"
#else
#define TL "+"
#define TR "+"
#define BL "+"
#define BR "+"
#define HL "="
#define VL "|"
#define SHADE ":"
#endif

void frame_line(char *left, char *right, int shadow) {
    int i;
    set_color(11);
    printf("  %s", left);
    for (i = 0; i < 44; i++) printf(HL);
    printf("%s", right);
    set_color(8);
    if (shadow) printf(SHADE);
    printf("\n");
}

void option(char *num, char *name, char *help, int color) {
    set_color(11); printf("  " VL "  ");
    set_color(14); printf("[%s] ", num);
    set_color(color); printf("%-10s", name);
    set_color(8); printf("%-28s", help);
    set_color(11); printf(VL);
    set_color(8); printf(SHADE "\n");   /* 3D shadow */
}

void screen(void) {
    int i;
#ifdef _WIN32
    system("cls");
#endif
    set_color(8);  printf("\n   .      *          .        +        .       *\n");
    set_color(15); printf("        /\\         ");
    set_color(13); printf("T I M E   M A C H I N E\n");
    set_color(15); printf("       |()|        ");
    set_color(11); printf("travel through your code\n");
    set_color(15); printf("      /|__|\\\n");
    set_color(12); printf("        /\\\n");
    set_color(8);  printf("   +        .       *                .       .\n");
    set_color(14);
    printf("   Saved moments: %d      Files on board: %d\n", machine.moment_count, machine.tracked_count);
    frame_line(TL, TR, 0);
    option("1", "start", "turn on the machine", 10);
    option("2", "add", "put a file on board", 10);
    option("3", "save", "save this moment", 10);
    option("4", "past", "see all saved moments", 15);
    option("5", "check", "what changed?", 15);
    option("6", "travel", "go to a past moment", 13);
    option("7", "back", "return to last save", 12);
    option("8", "map", "space map (web page)", 11);
    option("0", "exit", "leave the machine", 7);
    frame_line(BL, BR, 1);
    set_color(8);
    printf("   ");
    for (i = 0; i < 46; i++) printf(SHADE);
    printf("\n");
    set_color(7);
}

void menu(void) {
    char choice[20], s[512];
#ifdef _WIN32
    SetConsoleOutputCP(437);
#endif
    while (1) {
        read_machine();     
        screen();
        ask("Captain, your choice > ", choice, sizeof(choice));
        if (choice[0] == '0') break;
        printf("\n");
        if (choice[0] == '1') start();
        if (choice[0] == '2') { ask("File name: ", s, sizeof(s)); add(s); }
        if (choice[0] == '3') { ask("Message: ", s, sizeof(s)); save_moment(s); }
        if (choice[0] == '4') past();
        if (choice[0] == '5') check();
        if (choice[0] == '6') { past(); ask("Moment number: ", s, sizeof(s)); travel(s); }
        if (choice[0] == '7') back();
        if (choice[0] == '8') map();
        ask("\n  Press Enter to continue...", s, sizeof(s));
    }
}

int main(int argc, char *argv[]) {
    char *cmd;
    if (argc < 2) { menu(); return 0; }
    cmd = argv[1];
    if (!strcmp(cmd, "start")) start();
    else if (!strcmp(cmd, "add") && argc > 2) add(argv[2]);
    else if (!strcmp(cmd, "save") && argc > 2) save_moment(argv[argc - 1]);
    else if (!strcmp(cmd, "past")) past();
    else if (!strcmp(cmd, "check")) check();
    else if (!strcmp(cmd, "travel") && argc > 2) travel(argv[2]);
    else if (!strcmp(cmd, "back")) back();
    else if (!strcmp(cmd, "map")) map();
    else printf("Unknown command.\n");
    return 0;
}
