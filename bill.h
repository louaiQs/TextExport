#ifndef BILL_H
#define BILL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>


/* =========================================================
   louai's part 1/2: common types and constants
   ========================================================= */


#define MAX_NAME         50
#define MAX_ACCOUNT      20
#define MAX_PERIOD       8
#define MAX_LINE_NAME    40
#define MAX_UNIT         8
#define MAX_INPUT        100
#define MAX_INPUT_VALUE  1000000000.0

#define HISTORY_FILE     "history.txt"

/* service ids */
#define SERVICE_ELECTRICITY  1
#define SERVICE_GAS          2
#define SERVICE_WATER        3
#define SERVICE_PHONE        4
#define SERVICE_INTERNET     5
#define SERVICE_RENT         6
#define SERVICE_WASTE        7
#define SERVICE_DIGITAL      8
#define NB_SERVICES          8

/* special menu choices */
#define MENU_FINISH    0
#define MENU_CANCEL    9

/* line kinds*/
#define LINE_INDEXED   0
#define LINE_QUANTITY  1
#define LINE_FLAT      2

/* annex b test case */
#define ANNEX_B_BEFORE_TAX  3982.00
#define ANNEX_B_VAT          577.38
#define ANNEX_B_WITH_TAX    4559.38


/* one row of the invoice ) */
typedef struct {
    char   name[MAX_LINE_NAME];
    char   unit[MAX_UNIT];
    int    kind;
    double previous;
    double current;
    double consumption;
    double amount_before_tax;
    double vat_rate;
    double vat_amount;
    double amount_with_tax;
} BillLine;

/* invoice */
typedef struct {
    char      customer_name[MAX_NAME];
    char      account_number[MAX_ACCOUNT];
    char      period[MAX_PERIOD];
    time_t    created;
    BillLine *lines;
    int       line_count;
    int       line_capacity;
    double    total_before_tax;
    double    total_vat;
    double    total_with_tax;
} Bill;


/* =========================================================
   mohamed's part: electricity + internet
   ========================================================= */


#define ELEC_TIER1_LIMIT     100.0
#define ELEC_TIER2_LIMIT     300.0
#define ELEC_TIER1_PRICE     2.00
#define ELEC_TIER2_PRICE     4.00
#define ELEC_TIER3_PRICE     6.00
#define ELEC_FIXED_FEE       100.0
#define ELEC_VAT_RATE        9.0

#define INTERNET_PACK_4      1
#define INTERNET_PACK_8      2
#define INTERNET_PACK_20     3
#define INTERNET_CANCEL      0
#define INTERNET_PRICE_4     1000.0
#define INTERNET_PRICE_8     1500.0
#define INTERNET_PRICE_20    2500.0
#define INTERNET_VAT_RATE    19.0

void electricity_service(Bill *bill);
void internet_service(Bill *bill);

double electricity_amount(double consumption);

double internet_amount(int package);

int internet_speed(int package);


/* =========================================================
   lina's part: water + telephone
   ========================================================= */


#define WATER_TIER1_LIMIT      20.0
#define WATER_TIER2_LIMIT      40.0
#define WATER_TIER1_RATE        6.0
#define WATER_TIER2_RATE       20.0
#define WATER_TIER3_RATE       40.0
#define WATER_FIXED_FEE       100.0
#define WATER_SANITATION_RATE  10.0
#define WATER_VAT_RATE          9.0

#define PHONE_SUBSCRIPTION_PRICE  600.0
#define PHONE_INCLUDED_MINUTES    100
#define PHONE_EXTRA_MINUTE_PRICE  3.0
#define PHONE_VAT_RATE            19.0
#define PHONE_MAX_MINUTES         44640

void water_service(Bill *bill);
void phone_service(Bill *bill);

double calculate_water_amount(double consumption);

double calculate_phone_amount(int minutes);


/* =========================================================
   kamar's part: rent + waste collection
   ========================================================= */


#define RENT_VAT_RATE        0.0
#define RENT_MAX_MONTHLY     500000.0
#define RENT_MAX_MONTHS      24

#define WASTE_PACK_SMALL     1
#define WASTE_PACK_MEDIUM    2
#define WASTE_PACK_LARGE     3
#define WASTE_PACK_CUSTOM    4
#define WASTE_CANCEL         0
#define WASTE_PRICE_SMALL    100.0
#define WASTE_PRICE_MEDIUM   200.0
#define WASTE_PRICE_LARGE    300.0
#define WASTE_MAX_CUSTOM     100000.0
#define WASTE_VAT_RATE       0.0

void rent_service(Bill *bill);
void waste_service(Bill *bill);

double rent_amount(double monthly_rent, int months);

double waste_amount(int package);


/* =========================================================
   iyad's part: gas + digital services
   ========================================================= */


#define GAS_TIER1_LIMIT       100.0
#define GAS_TIER2_LIMIT       300.0
#define GAS_TIER1_RATE          1.50
#define GAS_TIER2_RATE          3.00
#define GAS_TIER3_RATE          4.50
#define GAS_FIXED_FEE          50.0
#define GAS_VAT_RATE            9.0

#define DIGITAL_MAX_MONTHLY_PRICE MAX_INPUT_VALUE
#define DIGITAL_MAX_VAT_RATE     100.0

void gas_service(Bill *bill);
void digital_service(Bill *bill);

double gas_amount(double consumption);

double digital_amount(double monthly_price);


/* =========================================================
   louai's part (2/2): console ui and shared declarations
   ========================================================= */


/* color styles */
typedef enum {
    UI_DEFAULT = 0,
    UI_TITLE,
    UI_HEADING,
    UI_SUCCESS,
    UI_ERROR,
    UI_WARNING,
    UI_TOTAL,
    UI_MUTED
} UiStyle;

void ui_init(void);

void ui_style(UiStyle style);

void ui_reset(void);

void ui_success(const char *fmt, ...);

void ui_error(const char *fmt, ...);

void ui_warning(const char *fmt, ...);


double read_double(const char *prompt, double min, double max);

int read_int(const char *prompt, int min, int max);

void read_text(const char *prompt, char *dest, int size);

int read_yes_no(const char *prompt);

void read_indexes(const char *service_name, double *previous, double *current);


double compute_vat(double amount_before_tax, double vat_rate);


void bill_init(Bill *bill);

void bill_free(Bill *bill);

int bill_add_line(Bill *bill, const char *name, const char *unit, int kind,
                  double previous, double current, double consumption,
                  double amount_before_tax, double vat_rate);

void bill_load_annex_b(Bill *bill);


void read_customer_info(Bill *bill);


int menu_main(void);

int menu_services(const int selected[]);

int menu_export(void);


void bill_display(const Bill *bill);


int history_save(const Bill *bill);

void history_show(void);


int export_bill_pdf(const Bill *bill);

int export_bill_png(const Bill *bill);

#endif
