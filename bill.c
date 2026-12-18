#include "bill.h"
#include "textexport.h"

#include <stdarg.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif


/* helpers declarations */
static int confirm_service(const char *question, const char *cancel_msg);
static void run_indexed_service(Bill *bill, const char *name, const char *unit,
                                double (*calculator)(double), double vat_rate);


/* =========================================================
   mohamed's part: electricity + internet
   ========================================================= */
void electricity_service(Bill *bill)
{
    /* the shared helper handles the reading, the preview and the confirmation */
    run_indexed_service(bill, "Electricity", "kWh", electricity_amount,
                        ELEC_VAT_RATE);
}

void internet_service(Bill *bill)
{
    int package;
    char line_name[MAX_LINE_NAME];

    if (bill == NULL) {
        ui_error("  Error: the bill is not available.\n");
        return;
    }

    printf("  --- Internet packages ---\n");
    printf("  %d. 4 Mbps  : %.2f DA\n", INTERNET_PACK_4, INTERNET_PRICE_4);
    printf("  %d. 8 Mbps  : %.2f DA\n", INTERNET_PACK_8, INTERNET_PRICE_8);
    printf("  %d. 20 Mbps : %.2f DA\n", INTERNET_PACK_20, INTERNET_PRICE_20);
    printf("  %d. Cancel\n", INTERNET_CANCEL);

    package = read_int("  Your package: ", INTERNET_CANCEL, INTERNET_PACK_20);
    if (package == INTERNET_CANCEL) {
        ui_warning("  Internet cancelled, nothing was added.\n");
        return;
    }

    snprintf(line_name, sizeof line_name, "Internet %d Mbps",
             internet_speed(package));
    if (bill_add_line(bill, line_name, "", LINE_FLAT, 0.0, 0.0, 0.0,
                      internet_amount(package), INTERNET_VAT_RATE)) {
        ui_success("  %s added to the bill.\n", line_name);
    }
}

/* progressive electricity tarrif: fixed fee plus three consumption tiers */
double electricity_amount(double consumption)
{
    double amount = ELEC_FIXED_FEE;

    if (consumption < 0.0) {
        return -1.0;
    }

    /*everything up to 100 kwh */
    if (consumption <= ELEC_TIER1_LIMIT) {
        return amount + consumption * ELEC_TIER1_PRICE;
    }
    amount += ELEC_TIER1_LIMIT * ELEC_TIER1_PRICE;

    /* the part between 100 and 300 kwh */
    if (consumption <= ELEC_TIER2_LIMIT) {
        return amount + (consumption - ELEC_TIER1_LIMIT) * ELEC_TIER2_PRICE;
    }
    amount += (ELEC_TIER2_LIMIT - ELEC_TIER1_LIMIT) * ELEC_TIER2_PRICE;

    /* everything above 300 kwh */
    amount += (consumption - ELEC_TIER2_LIMIT) * ELEC_TIER3_PRICE;
    return amount;
}

double internet_amount(int package)
{
    switch (package) {
    case INTERNET_PACK_4:
        return INTERNET_PRICE_4;
    case INTERNET_PACK_8:
        return INTERNET_PRICE_8;
    case INTERNET_PACK_20:
        return INTERNET_PRICE_20;
    default:
        return -1.0;
    }
}

int internet_speed(int package)
{
    switch (package) {
    case INTERNET_PACK_4:
        return 4;
    case INTERNET_PACK_8:
        return 8;
    case INTERNET_PACK_20:
        return 20;
    default:
        return 0;
    }
}


/* =========================================================
   lina's part: water + telephone
   ========================================================= */
void water_service(Bill *bill)
{
    /* water also uses the shared indexed service helper */
    run_indexed_service(bill, "Water", "m3", calculate_water_amount,
                        WATER_VAT_RATE);
}

void phone_service(Bill *bill)
{
    int minutes;
    double amount;

    printf("\n  --- Telephone ---\n");
    printf("  Subscription: %.2f DA (%d minutes included), "
           "%.2f DA per extra minute.\n", PHONE_SUBSCRIPTION_PRICE,
           PHONE_INCLUDED_MINUTES, PHONE_EXTRA_MINUTE_PRICE);
    minutes = read_int("  Minutes used: ", 0, PHONE_MAX_MINUTES);
    amount = calculate_phone_amount(minutes);
    if (amount < 0.0) {
        ui_error("  Error: the telephone amount is invalid.\n");
        return;
    }

    ui_style(UI_TOTAL);
    printf("  Amount before tax: %.2f DA\n", amount);
    ui_reset();

    if (!confirm_service("  Add telephone to the bill? (y/n): ",
                         "  Telephone cancelled.\n")) {
        return;
    }
    if (bill_add_line(bill, "Telephone", "min", LINE_QUANTITY, 0.0, 0.0,
                      (double)minutes, amount, PHONE_VAT_RATE)) {
        ui_success("  Telephone added to the bill.\n");
    }
}

/* water price = tiered volume price + 10% sanitation + fixed fee */
double calculate_water_amount(double consumption)
{
    double amount;
    double sanitation_amount;

    if (consumption < 0.0) {
        return -1;
    }
    if (consumption <= WATER_TIER1_LIMIT) {
        amount = consumption * WATER_TIER1_RATE;
    } else if (consumption <= WATER_TIER2_LIMIT) {
        amount = WATER_TIER1_LIMIT * WATER_TIER1_RATE
                 + (consumption - WATER_TIER1_LIMIT) * WATER_TIER2_RATE;
    } else {
        amount = WATER_TIER1_LIMIT * WATER_TIER1_RATE
                 + (WATER_TIER2_LIMIT - WATER_TIER1_LIMIT) * WATER_TIER2_RATE
                 + (consumption - WATER_TIER2_LIMIT) * WATER_TIER3_RATE;
    }
    /* sanitation is a percentage of the water part only */
    sanitation_amount = amount * WATER_SANITATION_RATE / 100.0;
    return amount + sanitation_amount + WATER_FIXED_FEE;
}

double calculate_phone_amount(int minutes)
{
    if (minutes < 0) {
        return -1;
    }
    /* the first 100 minutes are already included in the subscription */
    if (minutes <= PHONE_INCLUDED_MINUTES) {
        return PHONE_SUBSCRIPTION_PRICE;
    }
    return PHONE_SUBSCRIPTION_PRICE
           + (minutes - PHONE_INCLUDED_MINUTES) * PHONE_EXTRA_MINUTE_PRICE;
}


/* =========================================================
   kamar's part: rent + waste collection
   ========================================================= */
void rent_service(Bill *bill)
{
    double monthly;
    int months;
    double amount;

    if (bill == NULL) {
        ui_error("  Error: the bill is not available.\n");
        return;
    }

    printf("  --- Rent ---\n");
    monthly = read_double("  Monthly rent (DA)   : ", 0.0, RENT_MAX_MONTHLY);
    months = read_int("  Duration (months)   : ", 1, RENT_MAX_MONTHS);
    amount = rent_amount(monthly, months);
    if (amount < 0.0) {
        ui_error("  Error: the rent amount is invalid.\n");
        return;
    }

    ui_style(UI_TOTAL);
    printf("  Amount (no vat)     : %.2f DA\n", amount);
    ui_reset();

    if (!confirm_service("  Add rent to the bill? (y/n) : ",
                         "  Rent cancelled, nothing was added.\n")) {
        return;
    }
    if (bill_add_line(bill, "Rent", "month", LINE_QUANTITY, 0.0, 0.0,
                      (double)months, amount, RENT_VAT_RATE)) {
        ui_success("  Rent added to the bill.\n");
    }
}

void waste_service(Bill *bill)
{
    int choice;
    double amount;

    if (bill == NULL) {
        ui_error("  Error: the bill is not available.\n");
        return;
    }

    printf("  --- Waste collection (per month) ---\n");
    printf("  %d. small home  : %.2f DA\n", WASTE_PACK_SMALL, WASTE_PRICE_SMALL);
    printf("  %d. medium home : %.2f DA\n", WASTE_PACK_MEDIUM, WASTE_PRICE_MEDIUM);
    printf("  %d. large home  : %.2f DA\n", WASTE_PACK_LARGE, WASTE_PRICE_LARGE);
    printf("  %d. my own amount\n", WASTE_PACK_CUSTOM);
    printf("  %d. cancel\n", WASTE_CANCEL);

    choice = read_int("  Your choice: ", WASTE_CANCEL, WASTE_PACK_CUSTOM);
    if (choice == WASTE_CANCEL) {
        ui_warning("  Waste collection cancelled, nothing was added.\n");
        return;
    }
    if (choice == WASTE_PACK_CUSTOM) {
        amount = read_double("  Your amount (DA): ", 0.0, WASTE_MAX_CUSTOM);
    } else {
        amount = waste_amount(choice);
    }
    if (amount < 0.0) {
        ui_error("  Error: the waste collection amount is invalid.\n");
        return;
    }

    ui_style(UI_TOTAL);
    printf("  Amount (no vat)     : %.2f DA\n", amount);
    ui_reset();

    if (!confirm_service("  Add waste collection to the bill? (y/n) : ",
                         "  Waste collection cancelled, nothing was added.\n")) {
        return;
    }
    if (bill_add_line(bill, "Waste collection", "", LINE_FLAT, 0.0, 0.0, 0.0,
                      amount, WASTE_VAT_RATE)) {
        ui_success("  Waste collection added to the bill.\n");
    }
}

double rent_amount(double monthly_rent, int months)
{
    if (monthly_rent < 0.0 || months < 0) {
        return -1.0;
    }
    return monthly_rent * months;
}

double waste_amount(int package)
{
    switch (package) {
    case WASTE_PACK_SMALL:
        return WASTE_PRICE_SMALL;
    case WASTE_PACK_MEDIUM:
        return WASTE_PRICE_MEDIUM;
    case WASTE_PACK_LARGE:
        return WASTE_PRICE_LARGE;
    default:
        return -1.0;
    }
}


/* =========================================================
   iyad's part: gas + digital services
   ========================================================= */
void gas_service(Bill *bill)
{
    /* gas shares the same indexed flow as electricity and water */
    run_indexed_service(bill, "Gas", "m3", gas_amount, GAS_VAT_RATE);
}

void digital_service(Bill *bill)
{
    char service_name[MAX_LINE_NAME];
    double monthly_price;
    double amount;
    double vat_rate;
    int added_count = 0;

    if (bill == NULL) {
        ui_error("  Error: the bill is not available.\n");
        return;
    }

    printf("\n  --- Digital subscriptions ---\n");
    if (!read_yes_no("  Add digital subscriptions? (y/n): ")) {
        ui_warning("  Digital services cancelled, nothing was added.\n");
        return;
    }

    /* the user chooses the vat rate because it changes from one
       digital provider to another */
    vat_rate = read_double("  VAT rate for these subscriptions (0-100 %): ",
                           0.0, DIGITAL_MAX_VAT_RATE);

    while (1) {
        read_text("  Subscription name (e.g. Netflix): ",
                  service_name, MAX_LINE_NAME);
        monthly_price = read_double("  Monthly price (DA): ",
                                    0.0, DIGITAL_MAX_MONTHLY_PRICE);
        amount = digital_amount(monthly_price);
        if (amount < 0.0) {
            ui_error("  Error: the subscription amount is invalid.\n");
            break;
        }

        ui_style(UI_TOTAL);
        printf("  Amount before tax  : %.2f DA\n", amount);
        ui_reset();

        if (read_yes_no("  Add this subscription to the bill? (y/n): ")) {
            if (!bill_add_line(bill, service_name, "month", LINE_FLAT,
                               0.0, 0.0, 0.0, amount, vat_rate)) {
                break;
            }
            added_count++;
            ui_success("  %s added to the bill.\n", service_name);
        } else {
            ui_warning("  %s was not added.\n", service_name);
        }

        if (!read_yes_no("  Add another digital subscription? (y/n): ")) {
            break;
        }
    }

    if (added_count == 0) {
        ui_warning("  No digital subscriptions were added.\n");
    } else {
        ui_success("  %d digital subscription(s) added.\n", added_count);
    }
}

/* progressive gas tarrif: fixed fee plus three consumption tiers */
double gas_amount(double consumption)
{
    double amount = GAS_FIXED_FEE;

    if (consumption < 0.0) {
        return -1.0;
    }

    /* first tier: up to 100 m3 */
    if (consumption <= GAS_TIER1_LIMIT) {
        return amount + consumption * GAS_TIER1_RATE;
    }
    amount += GAS_TIER1_LIMIT * GAS_TIER1_RATE;

    /* second tier: between 100 and 300 m3 */
    if (consumption <= GAS_TIER2_LIMIT) {
        return amount + (consumption - GAS_TIER1_LIMIT) * GAS_TIER2_RATE;
    }
    amount += (GAS_TIER2_LIMIT - GAS_TIER1_LIMIT) * GAS_TIER2_RATE;

    /* third tier: above 300 m3 */
    amount += (consumption - GAS_TIER2_LIMIT) * GAS_TIER3_RATE;
    return amount;
}

double digital_amount(double monthly_price)
{
    if (monthly_price < 0.0) {
        return -1.0;
    }

    /* digital subscriptions are charged at the price given by the user */
    return monthly_price;
}


/* =========================================================
   amara louai's part: console ui, inputs, bills, export
   ========================================================= */
#define TEXT_COLS 98
typedef char TextRow[TEXT_COLS + 1];


/* ---------- console colors using ansi escape codes ---------- */
static int color_on = 0;

static const char *style_code(UiStyle style)
{
    switch (style) {
    case UI_TITLE:   return "\x1b[1;96m";   /* bold bright cyan */
    case UI_HEADING: return "\x1b[1;94m";   /* bold bright blue */
    case UI_SUCCESS: return "\x1b[1;92m";   /* bold bright green */
    case UI_ERROR:   return "\x1b[1;91m";   /* bold bright red */
    case UI_WARNING: return "\x1b[1;33m";   /* bold yellow */
    case UI_TOTAL:   return "\x1b[1;93m";   /* bold bright yellow */
    case UI_MUTED:   return "\x1b[90m";     /* gray for borders */
    default:         return "\x1b[0m";
    }
}

void ui_init(void)
{
#ifdef _WIN32
    HANDLE handle = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;

    if (handle != INVALID_HANDLE_VALUE && GetConsoleMode(handle, &mode)) {
        /* ask the windows console to understand ansi escape codes.
           if the console is too old the colors stay disabled and the
           program still works with plain text. */
        if (!SetConsoleMode(handle, mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING)) {
            color_on = 0;
            return;
        }
    }
#endif
    /* the no_color variable is a common way to turn colors off */
    if (getenv("NO_COLOR") != NULL) {
        color_on = 0;
        return;
    }
    color_on = 1;
}

void ui_style(UiStyle style)
{
    if (color_on) {
        fputs(style_code(style), stdout);
    }
}

void ui_reset(void)
{
    if (color_on) {
        fputs("\x1b[0m", stdout);
    }
}

static void ui_print(UiStyle style, const char *fmt, va_list args)
{
    ui_style(style);
    vprintf(fmt, args);
    ui_reset();
}

void ui_success(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    ui_print(UI_SUCCESS, fmt, args);
    va_end(args);
}

void ui_error(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    ui_print(UI_ERROR, fmt, args);
    va_end(args);
}

void ui_warning(const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    ui_print(UI_WARNING, fmt, args);
    va_end(args);
}


/* ---------- shared service helpers ---------- */
static int confirm_service(const char *question, const char *cancel_msg)
{
    if (read_yes_no(question)) {
        return 1;
    }
    ui_warning("%s", cancel_msg);
    return 0;
}

static void show_indexed_preview(double consumption, const char *unit,
                                 double amount)
{
    printf("  Consumption        : %.2f %s\n", consumption, unit);
    ui_style(UI_TOTAL);
    printf("  Amount before tax  : %.2f DA\n", amount);
    ui_reset();
}

/* common flow for services that read a previous and a current index */
static void run_indexed_service(Bill *bill, const char *name, const char *unit,
                                double (*calculator)(double), double vat_rate)
{
    double previous;
    double current;
    double consumption;
    double amount;
    char label[64];
    char lower_name[64];
    char question[128];
    char cancel_text[128];
    size_t k;

    if (bill == NULL) {
        ui_error("  Error: the bill is not available.\n");
        return;
    }

    snprintf(label, sizeof label, "%s (%s)", name, unit);
    read_indexes(label, &previous, &current);
    consumption = current - previous;
    amount = calculator(consumption);
    if (amount < 0.0) {
        ui_error("  Error: the %s amount is invalid.\n", name);
        return;
    }
    show_indexed_preview(consumption, unit, amount);

    /* build the lowercase name for a natural sounding question */
    for (k = 0; name[k] != '\0' && k + 1 < sizeof lower_name; k++) {
        lower_name[k] = (char)tolower((unsigned char)name[k]);
    }
    lower_name[k] = '\0';
    snprintf(question, sizeof question, "  Add %s to the bill? (y/n): ",
             lower_name);
    snprintf(cancel_text, sizeof cancel_text,
             "  %s cancelled, nothing was added.\n", name);
    if (!confirm_service(question, cancel_text)) {
        return;
    }
    if (bill_add_line(bill, name, unit, LINE_INDEXED, previous, current,
                      consumption, amount, vat_rate)) {
        ui_success("  %s added to the bill.\n", name);
    }
}


/* ---------- text and keyboard input helpers ---------- */
static void trim(char *s)
{
    int start = 0;
    int end;

    while (s[start] == ' ' || s[start] == '\t') {
        start++;
    }
    if (start > 0) {
        memmove(s, s + start, strlen(s + start) + 1);
    }
    end = (int)strlen(s);
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t'
                       || s[end - 1] == '\r')) {
        s[--end] = '\0';
    }
}

/* read one line from the keyboard, the function will never recieve a
   buffer overflow because fgets is limited by size */
static void read_line(char *buf, int size)
{
    int len;
    int c;

    if (fgets(buf, size, stdin) == NULL) {
        printf("\nInput closed. Goodbye.\n");
        exit(0);
    }
    len = (int)strlen(buf);
    if (len > 0 && buf[len - 1] == '\n') {
        buf[len - 1] = '\0';
    } else {
        /* the line was too long, remove the rest so the next input
           starts on a clean line */
        while ((c = getchar()) != '\n' && c != EOF) {
        }
    }
    trim(buf);
}

double read_double(const char *prompt, double min, double max)
{
    char buf[MAX_INPUT];
    char *end;
    double value;
    int i;

    while (1) {
        printf("%s", prompt);
        read_line(buf, sizeof buf);
        /* accept the comma as decimal separator (french keyboards) */
        for (i = 0; buf[i] != '\0'; i++) {
            if (buf[i] == ',') {
                buf[i] = '.';
            }
        }
        if (buf[0] == '\0') {
            ui_error("  Error: nothing was typed.\n");
            continue;
        }
        value = strtod(buf, &end);
        /* the value != value test rejects nan values */
        if (*end != '\0' || value != value) {
            ui_error("  Error: '%s' is not a valid number.\n", buf);
            continue;
        }
        if (value < min) {
            ui_error("  Error: the value cannot be lower than %.2f.\n", min);
            continue;
        }
        if (value > max) {
            ui_error("  Error: the value cannot be greater than %.2f.\n", max);
            continue;
        }
        return value;
    }
}

int read_int(const char *prompt, int min, int max)
{
    char buf[MAX_INPUT];
    char *end;
    long value;

    while (1) {
        printf("%s", prompt);
        read_line(buf, sizeof buf);
        if (buf[0] == '\0') {
            ui_error("  Error: nothing was typed.\n");
            continue;
        }
        value = strtol(buf, &end, 10);
        if (*end != '\0') {
            ui_error("  Error: '%s' is not a whole number.\n", buf);
            continue;
        }
        if (value < min || value > max) {
            ui_error("  Error: invalid choice, type a number between %d and %d.\n",
                     min, max);
            continue;
        }
        return (int)value;
    }
}

void read_text(const char *prompt, char *dest, int size)
{
    char buf[MAX_INPUT];

    while (1) {
        printf("%s", prompt);
        read_line(buf, sizeof buf);
        if (buf[0] == '\0') {
            ui_error("  Error: this field cannot be empty.\n");
            continue;
        }
        /* check the lenght before copying into the destination */
        if ((int)strlen(buf) > size - 1) {
            ui_error("  Error: too long (maximum %d characters).\n", size - 1);
            continue;
        }
        strcpy(dest, buf);
        return;
    }
}

int read_yes_no(const char *prompt)
{
    char buf[MAX_INPUT];
    int i;

    while (1) {
        printf("%s", prompt);
        read_line(buf, sizeof buf);
        for (i = 0; buf[i] != '\0'; i++) {
            buf[i] = (char)tolower((unsigned char)buf[i]);
        }
        if (strcmp(buf, "y") == 0 || strcmp(buf, "yes") == 0) {
            return 1;
        }
        if (strcmp(buf, "n") == 0 || strcmp(buf, "no") == 0) {
            return 0;
        }
        ui_error("  Error: please answer with y (yes) or n (no).\n");
    }
}

void read_indexes(const char *service_name, double *previous, double *current)
{
    printf("  --- %s ---\n", service_name);
    *previous = read_double("  Previous index : ", 0.0, MAX_INPUT_VALUE);
    while (1) {
        *current = read_double("  Current index  : ", 0.0, MAX_INPUT_VALUE);
        if (*current >= *previous) {
            break;
        }
        /* a negative consumption is refused before any calculation */
        ui_error("  Error: the current index (%.2f) cannot be lower than the "
                 "previous index (%.2f).\n", *current, *previous);
    }
}


/* ---------- money helpers ---------- */
static double round_2(double x)
{
    if (x < 0.0) {
        return -round_2(-x);
    }
    /* work in cents and round half away from zero */
    return (double)(long long)(x * 100.0 + 0.5) / 100.0;
}

/* calcluate the vat amount of one line and round it to two decimals */
double compute_vat(double amount_before_tax, double vat_rate)
{
    return round_2(amount_before_tax * vat_rate / 100.0);
}


/* ---------- bill storage ---------- */
void bill_init(Bill *bill)
{
    memset(bill, 0, sizeof *bill);
    bill->created = time(NULL);
}

void bill_free(Bill *bill)
{
    free(bill->lines);
    bill->lines = NULL;
    bill->line_count = 0;
    bill->line_capacity = 0;
}

/* add one line, grow the dynamic array if needed and update the totals */
int bill_add_line(Bill *bill, const char *name, const char *unit, int kind,
                  double previous, double current, double consumption,
                  double amount_before_tax, double vat_rate)
{
    BillLine *line;
    BillLine *bigger;
    int new_capacity;

    if (bill == NULL || name == NULL) {
        return 0;
    }
    if (amount_before_tax < 0.0 || vat_rate < 0.0 || vat_rate > 100.0) {
        ui_error("  Internal error: invalid amount or VAT rate for '%s'.\n",
                 name);
        return 0;
    }

    if (bill->line_count == bill->line_capacity) {
        new_capacity = (bill->line_capacity == 0) ? 8 : bill->line_capacity * 2;
        bigger = realloc(bill->lines, (size_t)new_capacity * sizeof(BillLine));
        if (bigger == NULL) {
            ui_error("  Error: not enough memory to add '%s'.\n", name);
            return 0;
        }
        bill->lines = bigger;
        bill->line_capacity = new_capacity;
    }

    line = &bill->lines[bill->line_count];
    snprintf(line->name, sizeof line->name, "%s", name);
    snprintf(line->unit, sizeof line->unit, "%s", (unit != NULL) ? unit : "");
    line->kind = kind;
    line->previous = previous;
    line->current = current;
    line->consumption = consumption;
    line->amount_before_tax = round_2(amount_before_tax);
    line->vat_rate = vat_rate;
    line->vat_amount = compute_vat(line->amount_before_tax, vat_rate);
    line->amount_with_tax = round_2(line->amount_before_tax + line->vat_amount);
    bill->line_count++;

    bill->total_before_tax = round_2(bill->total_before_tax
                                     + line->amount_before_tax);
    bill->total_vat = round_2(bill->total_vat + line->vat_amount);
    bill->total_with_tax = round_2(bill->total_with_tax
                                   + line->amount_with_tax);
    return 1;
}

/* official annex b scenario, amounts are computed with the real tarrif
   functions so this test really checks the calculation code */
void bill_load_annex_b(Bill *bill)
{
    const double elec_prev = 1000.0;
    const double elec_curr = 1250.0;
    const double gas_prev = 500.0;
    const double gas_curr = 680.0;
    const double water_prev = 200.0;
    const double water_curr = 230.0;
    const double elec_cons = elec_curr - elec_prev;
    const double gas_cons = gas_curr - gas_prev;
    const double water_cons = water_curr - water_prev;

    snprintf(bill->customer_name, sizeof bill->customer_name,
             "Annex B Test Customer");
    snprintf(bill->account_number, sizeof bill->account_number, "TEST-0001");
    snprintf(bill->period, sizeof bill->period, "10/2026");

    bill_add_line(bill, "Electricity", "kWh", LINE_INDEXED,
                  elec_prev, elec_curr, elec_cons,
                  electricity_amount(elec_cons), ELEC_VAT_RATE);
    bill_add_line(bill, "Gas", "m3", LINE_INDEXED,
                  gas_prev, gas_curr, gas_cons,
                  gas_amount(gas_cons), GAS_VAT_RATE);
    bill_add_line(bill, "Water", "m3", LINE_INDEXED,
                  water_prev, water_curr, water_cons,
                  calculate_water_amount(water_cons), WATER_VAT_RATE);
    bill_add_line(bill, "Telephone", "min", LINE_QUANTITY,
                  0.0, 0.0, 130.0, calculate_phone_amount(130), PHONE_VAT_RATE);
    bill_add_line(bill, "Internet 8 Mbps", "", LINE_FLAT,
                  0.0, 0.0, 0.0, internet_amount(INTERNET_PACK_8),
                  INTERNET_VAT_RATE);
}

static int is_valid_account(const char *s)
{
    int i;

    for (i = 0; s[i] != '\0'; i++) {
        if (!isalnum((unsigned char)s[i]) && s[i] != '-' && s[i] != '_') {
            return 0;
        }
    }
    return 1;
}

static void read_account_number(Bill *bill)
{
    char buf[MAX_ACCOUNT];

    while (1) {
        read_text("  Account number  : ", buf, MAX_ACCOUNT);
        if (is_valid_account(buf)) {
            strcpy(bill->account_number, buf);
            return;
        }
        ui_error("  Error: use only letters, digits, '-' and '_' (no spaces).\n");
    }
}

static int parse_period(const char *text, int *month, int *year)
{
    char extra;

    if (sscanf(text, "%d/%d%c", month, year, &extra) != 2) {
        return 0;
    }
    return *month >= 1 && *month <= 12 && *year >= 2000 && *year <= 2100;
}

static void read_billing_period(Bill *bill)
{
    char buf[MAX_INPUT];
    int month;
    int year;

    while (1) {
        read_text("  Billing period (MM/YYYY, example 10/2026) : ", buf,
                  (int)sizeof buf);
        if (parse_period(buf, &month, &year)) {
            snprintf(bill->period, sizeof bill->period, "%02d/%04d",
                     month, year);
            return;
        }
        ui_error("  Error: invalid period. Month 01-12 and year 2000-2100, "
                 "for example 10/2026.\n");
    }
}

void read_customer_info(Bill *bill)
{
    ui_style(UI_HEADING);
    printf("\n--- Customer information ---\n");
    ui_reset();

    read_text("  Customer name   : ", bill->customer_name, MAX_NAME);
    read_account_number(bill);
    read_billing_period(bill);
}


/* ---------- menus ---------- */
static const char *SERVICE_NAMES[NB_SERVICES] = {
    "Electricity",
    "Gas",
    "Water",
    "Telephone",
    "Internet",
    "Rent",
    "Waste collection",
    "Digital services (Netflix, Claude AI, ...)"
};

int menu_main(void)
{
    ui_style(UI_TITLE);
    printf("\n==============================================\n");
    printf("      FACTUREUNIQUE - Unified Utility Bill\n");
    printf("==============================================\n");
    ui_reset();
    printf("  1. Issue a new bill\n");
    printf("  2. View the history of bills\n");
    printf("  3. Display test with the data of Annex B\n");
    printf("  0. Exit\n");
    ui_style(UI_MUTED);
    printf("----------------------------------------------\n");
    ui_reset();
    return read_int("Your choice: ", 0, 3);
}

int menu_services(const int selected[])
{
    int i;

    ui_style(UI_HEADING);
    printf("\n------------ CHOOSE THE SERVICES ------------\n");
    ui_reset();
    for (i = 0; i < NB_SERVICES; i++) {
        printf("  %d. %-44s", i + 1, SERVICE_NAMES[i]);
        if (selected[i]) {
            ui_success("[added]");
        }
        printf("\n");
    }
    printf("  %d. Cancel this bill\n", MENU_CANCEL);
    printf("  %d. Finish and show the bill\n", MENU_FINISH);
    ui_style(UI_MUTED);
    printf("----------------------------------------------\n");
    ui_reset();
    return read_int("Your choice: ", 0, MENU_CANCEL);
}

int menu_export(void)
{
    ui_style(UI_HEADING);
    printf("\n------------ EXPORT THE BILL ------------\n");
    ui_reset();
    printf("  1. Export as PDF (A4)\n");
    printf("  2. Export as PNG (A4)\n");
    printf("  0. Continue without exporting\n");
    ui_style(UI_MUTED);
    printf("-----------------------------------------\n");
    ui_reset();
    return read_int("Your choice: ", 0, 2);
}


/* ---------- invoice rendering ---------- */
/* copy a text keeping only printable ascii, utf-8 continuation bytes are
   skipped so a non ascii letter becomes one single '?' */
static void clean_copy(char *dest, size_t size, const char *src)
{
    size_t n = 0;
    size_t i;
    unsigned char c;

    for (i = 0; src[i] != '\0' && n + 1 < size; i++) {
        c = (unsigned char)src[i];
        if ((c & 0xC0) == 0x80) {
            continue;
        }
        dest[n++] = (c >= 32 && c <= 126) ? (char)c : '?';
    }
    dest[n] = '\0';
}

static void format_date(time_t t, char *out, size_t size, const char *format)
{
    struct tm *tm_info = localtime(&t);

    if (tm_info == NULL || strftime(out, size, format, tm_info) == 0) {
        snprintf(out, size, "unknown");
    }
}

static void format_cell(char *out, int width, double value)
{
    char tmp[40];

    snprintf(tmp, sizeof tmp, "%.2f", value);
    if ((int)strlen(tmp) > width) {
        /* the value does not fit in its column, fill the cell with '#' */
        memset(out, '#', (size_t)width);
        out[width] = '\0';
    } else {
        strcpy(out, tmp);
    }
}

static void make_border(char *row, char dash)
{
    static const int widths[7] = {20, 11, 11, 11, 13, 11, 13};
    int pos = 0;
    int i;
    int k;

    row[pos++] = '+';
    for (i = 0; i < 7; i++) {
        for (k = 0; k < widths[i]; k++) {
            row[pos++] = dash;
        }
        row[pos++] = '+';
    }
    row[pos] = '\0';
}

static void make_totals_row(char *out, const char *label, double value)
{
    char body[96];
    int len;

    snprintf(body, sizeof body, "%-17s: %12.2f DA", label, value);
    len = (int)strlen(body);
    if (len < TEXT_COLS) {
        snprintf(out, TEXT_COLS + 1, "%*s%s", TEXT_COLS - len, "", body);
    } else {
        snprintf(out, TEXT_COLS + 1, "%s", body);
    }
}

/* small writer that fills the array of text rows row by row */
typedef struct {
    TextRow *rows;
    int count;
} RowWriter;

static void writer_add(RowWriter *w, const char *fmt, ...)
{
    va_list args;

    va_start(args, fmt);
    vsnprintf(w->rows[w->count], sizeof(TextRow), fmt, args);
    va_end(args);
    w->count++;
}

static void writer_rule(RowWriter *w, char ch)
{
    memset(w->rows[w->count], ch, TEXT_COLS);
    w->rows[w->count][TEXT_COLS] = '\0';
    w->count++;
}

static void write_title(RowWriter *w)
{
    writer_rule(w, '=');
    writer_add(w, "%31s%s", "", "FACTUREUNIQUE - UNIFIED UTILITY BILL");
    writer_rule(w, '=');
}

static void write_customer_block(RowWriter *w, const Bill *bill)
{
    char date[32];
    char name[MAX_NAME];
    char account[MAX_ACCOUNT];

    clean_copy(name, sizeof name, bill->customer_name);
    clean_copy(account, sizeof account, bill->account_number);
    format_date(bill->created, date, sizeof date, "%Y-%m-%d %H:%M");
    writer_add(w, "Customer       : %s", name);
    writer_add(w, "Account number : %s", account);
    writer_add(w, "Billing period : %s", bill->period);
    writer_add(w, "Date           : %s", date);
    writer_add(w, "%s", "");
}

static void write_table_head(RowWriter *w)
{
    char border[TEXT_COLS + 1];

    make_border(border, '-');
    writer_add(w, "%s", border);
    writer_add(w, "| %-18s | %9s | %9s | %9s | %11s | %9s | %11s |",
               "Service", "Previous", "Current", "Consum.",
               "Before tax", "VAT", "With tax");
    make_border(border, '=');
    writer_add(w, "%s", border);
}

/* seperate column formatting is kept in one helper to keep
   render_bill short and readable */
static void write_line_row(RowWriter *w, const BillLine *line)
{
    char row_text[160];
    char line_name[MAX_LINE_NAME];
    char unit[MAX_UNIT];
    char label[MAX_LINE_NAME + MAX_UNIT + 8];
    char c_prev[12];
    char c_curr[12];
    char c_cons[12];
    char c_ht[12];
    char c_vat[12];
    char c_ttc[12];

    clean_copy(line_name, sizeof line_name, line->name);
    clean_copy(unit, sizeof unit, line->unit);
    if (unit[0] != '\0') {
        snprintf(label, sizeof label, "%s (%s)", line_name, unit);
    } else {
        snprintf(label, sizeof label, "%s", line_name);
    }

    if (line->kind == LINE_INDEXED) {
        format_cell(c_prev, 9, line->previous);
        format_cell(c_curr, 9, line->current);
    } else {
        strcpy(c_prev, "-");
        strcpy(c_curr, "-");
    }
    if (line->kind == LINE_FLAT) {
        strcpy(c_cons, "-");
    } else {
        format_cell(c_cons, 9, line->consumption);
    }
    format_cell(c_ht, 11, line->amount_before_tax);
    format_cell(c_vat, 9, line->vat_amount);
    format_cell(c_ttc, 11, line->amount_with_tax);

    snprintf(row_text, sizeof row_text,
             "| %-18.18s | %9s | %9s | %9s | %11s | %9s | %11s |",
             label, c_prev, c_curr, c_cons, c_ht, c_vat, c_ttc);
    writer_add(w, "%.*s", TEXT_COLS, row_text);
}

static void write_totals_block(RowWriter *w, const Bill *bill)
{
    char border[TEXT_COLS + 1];
    char row[TEXT_COLS + 1];

    make_border(border, '-');
    writer_add(w, "%s", border);
    writer_add(w, "%s", "");

    make_totals_row(row, "TOTAL BEFORE TAX", bill->total_before_tax);
    writer_add(w, "%s", row);
    make_totals_row(row, "TOTAL VAT", bill->total_vat);
    writer_add(w, "%s", row);
    make_totals_row(row, "TOTAL TO PAY", bill->total_with_tax);
    writer_add(w, "%s", row);

    memset(row, '=', TEXT_COLS);
    row[TEXT_COLS] = '\0';
    writer_add(w, "%s", row);
    writer_add(w, "%s", "All amounts are in Algerian dinars (DA).");
}

/* build every line of the invoice once, the same rows are used for the
   console display and for the pdf / png export */
static TextRow *render_bill(const Bill *bill, int *count)
{
    TextRow *rows;
    RowWriter writer;
    int i;

    rows = malloc((size_t)(bill->line_count + 20) * sizeof(TextRow));
    if (rows == NULL) {
        *count = 0;
        return NULL;
    }

    writer.rows = rows;
    writer.count = 0;
    write_title(&writer);
    write_customer_block(&writer, bill);
    write_table_head(&writer);
    for (i = 0; i < bill->line_count; i++) {
        write_line_row(&writer, &bill->lines[i]);
    }
    write_totals_block(&writer, bill);

    *count = writer.count;
    return rows;
}

static void print_styled_row(const char *row)
{
    if (strncmp(row, "FACTUREUNIQUE", 13) == 0) {
        ui_style(UI_TITLE);
        printf("%s\n", row);
        ui_reset();
    } else if (strstr(row, "TOTAL") != NULL) {
        ui_style(UI_TOTAL);
        printf("%s\n", row);
        ui_reset();
    } else if (strncmp(row, "| Service", 9) == 0) {
        ui_style(UI_HEADING);
        printf("%s\n", row);
        ui_reset();
    } else if (row[0] == '+' || row[0] == '=') {
        ui_style(UI_MUTED);
        printf("%s\n", row);
        ui_reset();
    } else {
        printf("%s\n", row);
    }
}

void bill_display(const Bill *bill)
{
    int count;
    int i;
    TextRow *rows = render_bill(bill, &count);

    if (rows == NULL) {
        ui_error("Error: not enough memory to display the bill.\n");
        return;
    }
    printf("\n");
    for (i = 0; i < count; i++) {
        print_styled_row(rows[i]);
    }
    free(rows);
}


/* ---------- history ---------- */
/* the history is a simple semicolon separated text file */
int history_save(const Bill *bill)
{
    FILE *f;
    char date[32];
    char name[MAX_NAME];
    char *semicolon;

    f = fopen(HISTORY_FILE, "a");
    if (f == NULL) {
        ui_warning("  Warning: the history file '%s' cannot be written.\n",
                   HISTORY_FILE);
        return 0;
    }
    format_date(bill->created, date, sizeof date, "%Y-%m-%d %H:%M");
    clean_copy(name, sizeof name, bill->customer_name);
    /* the semicolon is our field separator, replace it in the name */
    while ((semicolon = strchr(name, ';')) != NULL) {
        *semicolon = ' ';
    }
    fprintf(f, "%s;%s;%s;%s;%.2f;%.2f;%.2f\n", date, bill->account_number,
            name, bill->period, bill->total_before_tax, bill->total_vat,
            bill->total_with_tax);
    fclose(f);
    return 1;
}

static int split_fields(char *line, char *fields[], int max)
{
    int n = 0;
    char *p = line;

    fields[n++] = p;
    while (*p != '\0') {
        if (*p == ';') {
            *p = '\0';
            if (n < max) {
                fields[n++] = p + 1;
            }
        }
        p++;
    }
    return n;
}

void history_show(void)
{
    FILE *f;
    char line[256];
    char *fields[7];
    int count = 0;
    double sum = 0.0;
    char total_text[13];
    const char *border = "+-----+------------------+--------------+"
                         "----------------------+---------+--------------+";

    f = fopen(HISTORY_FILE, "r");
    if (f == NULL) {
        ui_warning("\nNo bill recorded yet.\n");
        return;
    }

    ui_style(UI_MUTED);
    printf("\n%s\n", border);
    ui_reset();
    ui_style(UI_HEADING);
    printf("| %-3s | %-16s | %-12s | %-20s | %-7s | %12s |\n",
           "No", "Date", "Account", "Customer", "Period", "Total to pay");
    ui_reset();
    ui_style(UI_MUTED);
    printf("%s\n", border);
    ui_reset();
    while (fgets(line, sizeof line, f) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (split_fields(line, fields, 7) != 7) {
            continue;
        }
        count++;
        sum += atof(fields[6]);
        format_cell(total_text, 12, atof(fields[6]));
        printf("| %3d | %-16.16s | %-12.12s | %-20.20s | %-7.7s | ",
               count, fields[0], fields[1], fields[2], fields[3]);
        ui_style(UI_TOTAL);
        printf("%12s", total_text);
        ui_reset();
        printf(" |\n");
    }
    fclose(f);

    if (count == 0) {
        printf("| %-85s |\n", "No bill recorded yet.");
    }
    ui_style(UI_MUTED);
    printf("%s\n", border);
    ui_reset();
    printf("Bills: %d    Sum of the amounts to pay: ", count);
    ui_style(UI_TOTAL);
    printf("%.2f DA\n", sum);
    ui_reset();
}


/* ---------- pdf / png export ---------- */
static void file_base(const Bill *bill, char *out, size_t size)
{
    char stamp[32];

    format_date(bill->created, stamp, sizeof stamp, "%Y%m%d_%H%M%S");
    snprintf(out, size, "bill_%s_%s", bill->account_number, stamp);
}

/* render the bill once and build the array of line pointers used by
   the textexport module */
static int build_export_payload(const Bill *bill, TextRow **rows_out,
                                const char ***lines_out, int *count_out)
{
    int count = 0;
    int i;
    TextRow *rows = render_bill(bill, &count);
    const char **lines;

    lines = (rows != NULL) ? malloc((size_t)count * sizeof *lines) : NULL;
    if (rows == NULL || lines == NULL) {
        free(rows);
        return 0;
    }
    for (i = 0; i < count; i++) {
        lines[i] = rows[i];
    }
    *rows_out = rows;
    *lines_out = lines;
    *count_out = count;
    return 1;
}

static int export_png_file(const Bill *bill, const char **lines, int count)
{
    char base[80];
    int pages;
    int p;

    file_base(bill, base, sizeof base);
    pages = te_export_png(base, lines, count);
    if (pages <= 0) {
        ui_error("  Error: the PNG file cannot be created.\n");
        return 0;
    }
    if (pages == 1) {
        ui_success("  PNG exported: ");
        printf("%s.png\n", base);
    }
    for (p = 1; pages > 1 && p <= pages; p++) {
        ui_success("  PNG exported: ");
        printf("%s_p%d.png\n", base, p);
    }
    return 1;
}

static int export_pdf_file(const Bill *bill, const char **lines, int count)
{
    char base[80];
    char path[100];

    file_base(bill, base, sizeof base);
    snprintf(path, sizeof path, "%s.pdf", base);
    if (!te_export_pdf(path, lines, count)) {
        ui_error("  Error: the PDF file cannot be created.\n");
        return 0;
    }
    ui_success("  PDF exported: ");
    printf("%s\n", path);
    return 1;
}

static int export_bill(const Bill *bill, int as_png)
{
    TextRow *rows = NULL;
    const char **lines = NULL;
    int count = 0;
    int ok;

    if (!build_export_payload(bill, &rows, &lines, &count)) {
        ui_error("  Error: not enough memory to export the bill.\n");
        return 0;
    }
    ok = as_png ? export_png_file(bill, lines, count)
                : export_pdf_file(bill, lines, count);
    free(lines);
    free(rows);
    return ok;
}

/* public entry points declared in bill.h */
int export_bill_pdf(const Bill *bill)
{
    return export_bill(bill, 0);
}

int export_bill_png(const Bill *bill)
{
    return export_bill(bill, 1);
}
