
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <signal.h>
#include <ctype.h>

#include "mongoose/mongoose.h"

#define ADMIN_ID "admin"
#define ADMIN_PASSWORD "1234"
#define PORT "8000"
#define DATA_FILE "data/vehicles.dat"

typedef struct
{
    char vehicle_number[30];
    char owner_name[50];
    char vehicle_type[30];
    char service_type[50];
    char service_date[20];
    double service_cost;
} Vehicle;

static volatile int running = 1;

// ==========================================
// SERVER CONTROL
// ==========================================

static void signal_handler(int signo)
{
    (void)signo;
    running = 0;
}

// ==========================================
// REMOVE EXTRA SPACES
// ==========================================

void clean_string(char *str)
{
    char *start = str;

    while (isspace((unsigned char)*start))
        start++;

    if (start != str)
        memmove(str, start, strlen(start) + 1);

    int len = (int)strlen(str);

    while (len > 0 && isspace((unsigned char)str[len - 1]))
    {
        str[len - 1] = '\0';
        len--;
    }
}

// ==========================================
// CHECK VEHICLE EXISTENCE
// ==========================================

int vehicle_exists(const char *number)
{
    FILE *fp = fopen(DATA_FILE, "rb");

    if (fp == NULL)
        return 0;

    Vehicle v;

    while (fread(&v, sizeof(Vehicle), 1, fp) == 1)
    {
        if (strcasecmp(v.vehicle_number, number) == 0)
        {
            fclose(fp);
            return 1;
        }
    }

    fclose(fp);
    return 0;
}

// ==========================================
// ADD VEHICLE
// ==========================================

void add_vehicle(struct mg_connection *c,
                 struct mg_http_message *hm)
{
    Vehicle v = {0};
    char cost[30] = "";

    mg_http_get_var(&hm->body, "vehicle_number",
                    v.vehicle_number,
                    sizeof(v.vehicle_number));

    mg_http_get_var(&hm->body, "owner_name",
                    v.owner_name,
                    sizeof(v.owner_name));

    mg_http_get_var(&hm->body, "vehicle_type",
                    v.vehicle_type,
                    sizeof(v.vehicle_type));

    mg_http_get_var(&hm->body, "service_type",
                    v.service_type,
                    sizeof(v.service_type));

    mg_http_get_var(&hm->body, "service_date",
                    v.service_date,
                    sizeof(v.service_date));

    mg_http_get_var(&hm->body, "service_cost",
                    cost, sizeof(cost));

    clean_string(v.vehicle_number);
    clean_string(v.owner_name);
    clean_string(v.vehicle_type);
    clean_string(v.service_type);
    clean_string(v.service_date);

    char *end;
    v.service_cost = strtod(cost, &end);

    if (v.vehicle_number[0] == '\0' ||
        v.owner_name[0] == '\0' ||
        v.vehicle_type[0] == '\0' ||
        v.service_type[0] == '\0' ||
        v.service_date[0] == '\0' ||
        cost[0] == '\0' ||
        *end != '\0' ||
        v.service_cost < 0)
    {
        mg_http_reply(c, 400,
                      "Content-Type: text/html\r\n",
                      "<h2>Invalid vehicle information!</h2>"
                      "<a href='/add_vehicle.html'>Go Back</a>");
        return;
    }

    if (vehicle_exists(v.vehicle_number))
    {
        mg_http_reply(c, 409,
                      "Content-Type: text/html\r\n",
                      "<h2>Vehicle already exists!</h2>"
                      "<a href='/add_vehicle.html'>Go Back</a>");
        return;
    }

    FILE *fp = fopen(DATA_FILE, "ab");

    if (fp == NULL)
    {
        mg_http_reply(c, 500, "",
                      "Unable to open vehicle data file.");
        return;
    }

    if (fwrite(&v, sizeof(Vehicle), 1, fp) != 1)
    {
        fclose(fp);

        mg_http_reply(c, 500, "",
                      "Unable to save vehicle record.");

        return;
    }

    fclose(fp);

    printf("Vehicle added: %s\n", v.vehicle_number);

    mg_http_reply(c, 200,
                  "Content-Type: text/html\r\n",
                  "<html><body style='background:#07152e;"
                  "color:white;font-family:Arial;text-align:center;"
                  "padding:80px'>"
                  "<h1>Vehicle Added Successfully!</h1>"
                  "<p>Vehicle record has been saved.</p>"
                  "<a style='color:#38a5ff' "
                  "href='/dashboard.html'>Dashboard</a><br><br>"
                  "<a style='color:#38a5ff' "
                  "href='/add_vehicle.html'>Add Another Vehicle</a>"
                  "</body></html>");
}

// ==========================================
// JSON STRING HELPER
// ==========================================

void append_json_string(char *output,
                        size_t capacity,
                        size_t *position,
                        const char *value)
{
    if (*position >= capacity)
        return;

    output[(*position)++] = '"';

    for (size_t i = 0; value[i] != '\0'; i++)
    {
        char ch = value[i];

        if (ch == '"' || ch == '\\')
        {
            if (*position + 2 >= capacity)
                break;

            output[(*position)++] = '\\';
            output[(*position)++] = ch;
        }
        else if (ch == '\n')
        {
            if (*position + 2 >= capacity)
                break;

            output[(*position)++] = '\\';
            output[(*position)++] = 'n';
        }
        else if (ch == '\r')
        {
            if (*position + 2 >= capacity)
                break;

            output[(*position)++] = '\\';
            output[(*position)++] = 'r';
        }
        else if ((unsigned char)ch >= 32)
        {
            if (*position + 1 >= capacity)
                break;

            output[(*position)++] = ch;
        }
    }

    if (*position < capacity)
        output[(*position)++] = '"';

    output[*position] = '\0';
}

// ==========================================
// VIEW ALL VEHICLES
// ==========================================

void view_vehicles(struct mg_connection *c)
{
    FILE *fp = fopen(DATA_FILE, "rb");

    char json[100000];
    size_t position = 0;

    json[0] = '\0';

    snprintf(json, sizeof(json), "{\"vehicles\":[");

    position = strlen(json);

    if (fp != NULL)
    {
        Vehicle v;
        int first = 1;

        while (fread(&v, sizeof(Vehicle), 1, fp) == 1)
        {
            char row[1000];

            if (!first)
            {
                if (position + 1 >= sizeof(json))
                    break;

                json[position++] = ',';
                json[position] = '\0';
            }

            snprintf(row, sizeof(row), "{\"number\":");

            size_t row_position = strlen(row);

            append_json_string(row, sizeof(row),
                               &row_position, v.vehicle_number);

            strcat(row, ",\"owner\":");
            row_position = strlen(row);

            append_json_string(row, sizeof(row),
                               &row_position, v.owner_name);

            strcat(row, ",\"type\":");
            row_position = strlen(row);

            append_json_string(row, sizeof(row),
                               &row_position, v.vehicle_type);

            strcat(row, ",\"service\":");
            row_position = strlen(row);

            append_json_string(row, sizeof(row),
                               &row_position, v.service_type);

            strcat(row, ",\"date\":");
            row_position = strlen(row);

            append_json_string(row, sizeof(row),
                               &row_position, v.service_date);

            char cost[80];

            snprintf(cost, sizeof(cost),
                     ",\"cost\":%.2f}", v.service_cost);

            strcat(row, cost);

            size_t row_length = strlen(row);

            if (position + row_length + 3 >= sizeof(json))
                break;

            strcat(json, row);

            position += row_length;

            first = 0;
        }

        fclose(fp);
    }

    strcat(json, "]}");

    mg_http_reply(c, 200,
                  "Content-Type: application/json\r\n"
                  "Cache-Control: no-store\r\n",
                  "%s", json);
}

// ==========================================
// SEARCH VEHICLE USING LINEAR SEARCH
// ==========================================

void search_vehicle(struct mg_connection *c,
                    struct mg_http_message *hm)
{
    char number[30] = "";

    mg_http_get_var(&hm->query, "number",
                    number, sizeof(number));

    clean_string(number);

    if (number[0] == '\0')
    {
        mg_http_reply(c, 400,
                      "Content-Type: text/plain\r\n",
                      "Please enter a vehicle number.");

        return;
    }

    FILE *fp = fopen(DATA_FILE, "rb");

    if (fp == NULL)
    {
        mg_http_reply(c, 404,
                      "Content-Type: text/plain\r\n",
                      "No vehicle records found.");

        return;
    }

    Vehicle v;
    int found = 0;

    // LINEAR SEARCH

    while (fread(&v, sizeof(Vehicle), 1, fp) == 1)
    {
        if (strcasecmp(v.vehicle_number, number) == 0)
        {
            found = 1;
            break;
        }
    }

    fclose(fp);

    if (found)
    {
        printf("Vehicle found: %s\n", v.vehicle_number);

        mg_http_reply(c, 200,
                      "Content-Type: text/plain\r\n",
                      "FOUND\n%s\n%s\n%s\n%s\n%s\n%.2f",
                      v.vehicle_number,
                      v.owner_name,
                      v.vehicle_type,
                      v.service_type,
                      v.service_date,
                      v.service_cost);
    }
    else
    {
        mg_http_reply(c, 404,
                      "Content-Type: text/plain\r\n",
                      "Vehicle not found.");
    }
}
// ==========================================
// DELETE VEHICLE
// ==========================================

void delete_vehicle(struct mg_connection *c,
                    struct mg_http_message *hm)
{
    char number[30] = "";

    mg_http_get_var(&hm->body, "vehicle_number",
                    number, sizeof(number));

    clean_string(number);

    if (number[0] == '\0')
    {
        mg_http_reply(c, 400,
                      "Content-Type: text/plain\r\n",
                      "Please enter a vehicle number.");

        return;
    }

    FILE *fp = fopen(DATA_FILE, "rb");

    if (fp == NULL)
    {
        mg_http_reply(c, 404, "",
                      "No vehicle records found.");

        return;
    }

    FILE *temp = fopen("data/temp.dat", "wb");

    if (temp == NULL)
    {
        fclose(fp);

        mg_http_reply(c, 500, "",
                      "Unable to create temporary file.");

        return;
    }

    Vehicle v;
    int found = 0;
    int write_error = 0;

    // Read every vehicle and copy records except the target

    while (fread(&v, sizeof(Vehicle), 1, fp) == 1)
    {
        if (strcasecmp(v.vehicle_number, number) == 0)
        {
            found = 1;
            continue;
        }

        if (fwrite(&v, sizeof(Vehicle), 1, temp) != 1)
        {
            write_error = 1;
            break;
        }
    }

    fclose(fp);
    fclose(temp);

    if (write_error)
    {
        remove("data/temp.dat");

        mg_http_reply(c, 500, "",
                      "Error while updating vehicle records.");

        return;
    }

    if (!found)
    {
        remove("data/temp.dat");

        mg_http_reply(c, 404,
                      "Content-Type: text/plain\r\n",
                      "Vehicle not found.");

        return;
    }

    if (rename("data/temp.dat", DATA_FILE) != 0)
    {
        remove("data/temp.dat");

        mg_http_reply(c, 500, "",
                      "Unable to update vehicle data file.");

        return;
    }

    printf("Vehicle deleted: %s\n", number);

    mg_http_reply(c, 200,
                  "Content-Type: text/html\r\n",
                  "<html><body style='background:#07152e;"
                  "color:white;font-family:Arial;text-align:center;"
                  "padding:80px'>"
                  "<h1>Vehicle Deleted Successfully!</h1>"
                  "<p>The vehicle record has been removed.</p>"
                  "<a style='color:#38a5ff' "
                  "href='/dashboard.html'>Back to Dashboard</a>"
                  "</body></html>");
}

// ==========================================
// MAIN HTTP EVENT HANDLER
// ==========================================

static void event_handler(struct mg_connection *c,
                          int ev,
                          void *ev_data)
{
    if (ev != MG_EV_HTTP_MSG)
        return;

    struct mg_http_message *hm =
        (struct mg_http_message *)ev_data;

    // LOGIN

    if (mg_match(hm->uri, mg_str("/login"), NULL) &&
        mg_match(hm->method, mg_str("POST"), NULL))
    {
        char username[100] = "";
        char password[100] = "";

        mg_http_get_var(&hm->body, "username",
                        username, sizeof(username));

        mg_http_get_var(&hm->body, "password",
                        password, sizeof(password));

        if (strcmp(username, ADMIN_ID) == 0 &&
            strcmp(password, ADMIN_PASSWORD) == 0)
        {
            mg_http_reply(c, 302,
                          "Location: /dashboard.html\r\n", "");
        }
        else
        {
            mg_http_reply(c, 401,
                          "Content-Type: text/html\r\n",
                          "<h2>Invalid Login!</h2>"
                          "<a href='/'>Try Again</a>");
        }
    }

    // VIEW VEHICLES

    else if (mg_match(hm->uri, mg_str("/vehicles"), NULL) &&
             mg_match(hm->method, mg_str("GET"), NULL))
    {
        view_vehicles(c);
    }

    // ADD VEHICLE

    else if (mg_match(hm->uri, mg_str("/add"), NULL) &&
             mg_match(hm->method, mg_str("POST"), NULL))
    {
        add_vehicle(c, hm);
    }

    // SEARCH VEHICLE

    else if (mg_match(hm->uri, mg_str("/search"), NULL) &&
             mg_match(hm->method, mg_str("GET"), NULL))
    {
        search_vehicle(c, hm);
    }
    // DELETE VEHICLE

else if (mg_match(hm->uri, mg_str("/delete"), NULL) &&
         mg_match(hm->method, mg_str("POST"), NULL))
{
    delete_vehicle(c, hm);
}

    // LOGOUT

    else if (mg_match(hm->uri, mg_str("/logout"), NULL))
    {
        mg_http_reply(c, 302,
                      "Location: /\r\n", "");
    }

    // SERVE HTML, CSS AND JS FILES

    else
    {
        struct mg_http_serve_opts options = {0};

        options.root_dir = "web";

        mg_http_serve_dir(c, hm, &options);
    }
}

// ==========================================
// MAIN FUNCTION
// ==========================================

int main(void)
{
    struct mg_mgr manager;

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    printf("\n");
    printf("========================================\n");
    printf(" VEHICLE SERVICE MANAGEMENT SYSTEM\n");
    printf("========================================\n");

    mg_mgr_init(&manager);

    if (mg_http_listen(&manager,
                       "http://0.0.0.0:" PORT,
                       event_handler,
                       NULL) == NULL)
    {
        printf("Unable to start server!\n");

        mg_mgr_free(&manager);

        return 1;
    }

    printf("\nServer started successfully!\n");
    printf("Website: http://localhost:%s\n", PORT);
    printf("Admin ID: admin\n");
    printf("Password: 1234\n");

    printf("\nPress Ctrl+C to stop.\n");

    while (running)
    {
        mg_mgr_poll(&manager, 1000);
    }

    mg_mgr_free(&manager);

    printf("\nServer stopped.\n");

    return 0;
}
