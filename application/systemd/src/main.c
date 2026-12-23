#include "systemd.h"

int main(void)
{
    string *dist = syscall(LISTDIST);
    if (dist == NULL) {
        printf("error: listdist failed\n");
        return 1;
    } else {
        int found = 0;

        for (int i = 0; dist[i] != NULL; i++) {
            if (strcmp(dist[i], "etc") == 0) {
                found = 1;
                break;
            }
        }
        if (found)
            printf("etc found\n");
        else
            printf("etc not found\n");
    }
    string manifest = syscall(READFILE, "etc/startlist.json");
    string *mjson = json_analysis(manifest);
    if (mjson == NULL) {
        printf("error: json_analysis failed\n");
        return 1;
    } else
        printf("mjson: %s\n", *mjson);
    exec_list(*mjson);
    free(dist);
    free(manifest);
    return 0;
}
