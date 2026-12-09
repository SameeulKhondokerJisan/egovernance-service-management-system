#include <stdio.h>
#include <limits.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>


/* ===================== INPUT HELPERS ===================== */
/* Every read takes one whole line, so a wrong entry cannot leave text behind for the next prompt.
   A line longer than the field is refused and asked for again, never cut short and saved.
   Windows line endings (\r\n) are accepted. At the end of input (Ctrl+D, or a closed pipe)
   the program exits instead of looping. */

static void read_line(char *buf, size_t size) {
    for (;;) {
        if (!fgets(buf, (int)size, stdin)) {
            printf("\n");
            exit(EXIT_SUCCESS);
        }
        size_t len = strcspn(buf, "\n");
        int too_long = 0;
        if (buf[len] == '\n') {
            buf[len] = '\0';
        } else {
            /* The buffer filled up: the line fits only if its end comes next. */
            int c = getchar();
            if (c == '\r') {
                c = getchar();
            }
            if (c != '\n' && c != EOF) {
                too_long = 1;
                while ((c = getchar()) != '\n' && c != EOF) {
                }
            }
        }
        len = strlen(buf);
        if (len > 0 && buf[len - 1] == '\r') {
            buf[len - 1] = '\0';
        }
        if (!too_long) {
            return;
        }
        printf("Too long (at most %lu characters). Try again: ", (unsigned long)(size - 1));
    }
}

static void read_int(int *out) {
    char buf[64];
    for (;;) {
        char *end;
        read_line(buf, sizeof(buf));
        errno = 0;
        long v = strtol(buf, &end, 10);
        while (*end == ' ' || *end == '\t') end++;
        if (end != buf && *end == '\0' && errno == 0 && v >= INT_MIN && v <= INT_MAX) {
            *out = (int)v;
            return;
        }
        printf("Please enter a whole number: ");
    }
}

static void read_float(float *out) {
    char buf[64];
    for (;;) {
        char *end;
        read_line(buf, sizeof(buf));
        errno = 0;
        float v = strtof(buf, &end);
        while (*end == ' ' || *end == '\t') end++;
        if (end != buf && *end == '\0' && errno == 0) {
            *out = v;
            return;
        }
        printf("Please enter a number: ");
    }
}

/* =========================================================
   GOVERNMENT E-GOVERNANCE SERVICE MANAGEMENT SYSTEM
   ========================================================= */

/* ===================== STRUCTURES ===================== */

typedef struct {
    int id;
    char username[30];
    unsigned long password_hash;
} User;

typedef struct {
    int citizen_id;
    char name[50];
    char address[100];
    char service_type[50];
    char status[20];   // Pending / Approved / Rejected
} ServiceRequest;

typedef struct {
    int tax_id;
    int citizen_id;
    float income;
    float tax_amount;
} TaxRecord;

/* ===================== UTILITIES ===================== */

unsigned long hashPassword(const char *str) {
    unsigned long hash = 5381;
    int c;
    while ((c = *str++))
        hash = ((hash << 5) + hash) + c;
    return hash;
}

void logActivity(const char *msg) {
    FILE *fp = fopen("egov_logs.txt", "a");
    if (!fp) return;
    time_t now = time(NULL);
    fprintf(fp, "%s - %s\n", ctime(&now), msg);
    fprintf(fp, "--------------------------------\n");
    fclose(fp);
}

/* ===================== AUTH ===================== */

void initializeAdmin(void) {
    FILE *fp = fopen("egov_users.dat", "rb");
    if (fp) { fclose(fp); return; }

    fp = fopen("egov_users.dat", "wb");

    if (!fp) {

        perror("Cannot create egov_users.dat");

        exit(EXIT_FAILURE);

    }
    User admin = {1, "admin", hashPassword("admin123")};
    fwrite(&admin, sizeof(User), 1, fp);
    fclose(fp);
}

int login(void) {
    char username[30], password[30];
    unsigned long hash;
    User u;

    printf("Username: ");
    read_line(username, sizeof(username));
    printf("Password: ");
    read_line(password, sizeof(password));

    hash = hashPassword(password);

    FILE *fp = fopen("egov_users.dat", "rb");
    if (!fp) return 0;

    while (fread(&u, sizeof(User), 1, fp)) {
        if (strcmp(u.username, username) == 0 && u.password_hash == hash) {
            fclose(fp);
            logActivity("Admin login successful.");
            return 1;
        }
    }

    fclose(fp);
    printf("Invalid credentials.\n");
    return 0;
}

/* ===================== SERVICE REQUEST ===================== */

void submitRequest(void) {
    FILE *fp = fopen("service_requests.dat", "ab");
    if (!fp) return;

    ServiceRequest sr;
    printf("Citizen ID: "); read_int(&sr.citizen_id);
    printf("Name: "); read_line(sr.name, sizeof(sr.name));
    printf("Address: "); read_line(sr.address, sizeof(sr.address));
    printf("Service Type: "); read_line(sr.service_type, sizeof(sr.service_type));
    snprintf(sr.status, sizeof(sr.status), "%s", "Pending");

    fwrite(&sr, sizeof(ServiceRequest), 1, fp);
    fclose(fp);
    logActivity("Service request submitted.");
}

void viewRequests(void) {
    FILE *fp = fopen("service_requests.dat", "rb");
    if (!fp) return;

    ServiceRequest sr;
    printf("\n--- Service Requests ---\n");
    while (fread(&sr, sizeof(ServiceRequest), 1, fp)) {
        printf("Citizen:%d | %s | Service:%s | Status:%s\n",
               sr.citizen_id, sr.name, sr.service_type, sr.status);
    }
    fclose(fp);
}

void updateRequestStatus(void) {
    FILE *fp = fopen("service_requests.dat", "rb+");
    if (!fp) return;

    int id;
    char new_status[20];
    ServiceRequest sr;

    printf("Citizen ID: "); read_int(&id);
    printf("New Status (Approved/Rejected): "); read_line(new_status, sizeof(new_status));

    while (fread(&sr, sizeof(ServiceRequest), 1, fp)) {
        if (sr.citizen_id == id) {
            snprintf(sr.status, sizeof(sr.status), "%s", new_status);
            fseek(fp, -sizeof(ServiceRequest), SEEK_CUR);
            fwrite(&sr, sizeof(ServiceRequest), 1, fp);
            printf("Status updated.\n");
            logActivity("Service request status updated.");
            break;
        }
    }

    fclose(fp);
}

/* ===================== TAX MODULE ===================== */

void calculateTax(void) {
    FILE *fp = fopen("tax_records.dat", "ab");
    if (!fp) return;

    TaxRecord tr;
    printf("Tax Record ID: "); read_int(&tr.tax_id);
    printf("Citizen ID: "); read_int(&tr.citizen_id);
    printf("Annual Income: "); read_float(&tr.income);

    tr.tax_amount = tr.income * 0.15;

    fwrite(&tr, sizeof(TaxRecord), 1, fp);
    fclose(fp);

    printf("Calculated Tax: %.2f\n", tr.tax_amount);
    logActivity("Tax calculated.");
}

/* ===================== ANALYTICS ===================== */

void taxAnalytics(void) {
    FILE *fp = fopen("tax_records.dat", "rb");
    if (!fp) return;

    TaxRecord tr;
    float arr[500];
    int n = 0;

    while (fread(&tr, sizeof(TaxRecord), 1, fp) && n < 500) {
        arr[n++] = tr.tax_amount;
    }
    fclose(fp);

    if (n == 0) {
        printf("No tax data.\n");
        return;
    }

    float sum = 0;
    for (int i = 0; i < n; i++) sum += arr[i];
    float mean = sum / n;

    float variance = 0;
    for (int i = 0; i < n; i++)
        variance += pow(arr[i] - mean, 2);
    variance /= n;

    float std = sqrt(variance);

    printf("\n--- Tax Analytics ---\n");
    printf("Total Records: %d\n", n);
    printf("Average Tax: %.2f\n", mean);
    printf("Variance: %.2f\n", variance);
    printf("Standard Deviation: %.2f\n", std);

    logActivity("Tax analytics generated.");
}

/* ===================== MAIN ===================== */

int main(void) {
    initializeAdmin();

    printf("=== E-GOVERNANCE SERVICE SYSTEM ===\n");

    if (!login()) return 0;

    int choice;

    while (1) {
        printf("\n1.Submit Service Request\n");
        printf("2.View Requests\n");
        printf("3.Update Request Status\n");
        printf("4.Calculate Tax\n");
        printf("5.Tax Analytics\n");
        printf("6.Exit\n");
        printf("Choice: ");
        read_int(&choice);

        switch (choice) {
            case 1: submitRequest(); break;
            case 2: viewRequests(); break;
            case 3: updateRequestStatus(); break;
            case 4: calculateTax(); break;
            case 5: taxAnalytics(); break;
            case 6:
                logActivity("System exited.");
                exit(0);
            default:
                printf("Invalid choice.\n");
        }
    }

    return 0;
}
