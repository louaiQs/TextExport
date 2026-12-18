#include "bill.h"

/* dispatch the chosen service to the right module */
static void run_service(int choice, Bill *bill)
{
    switch (choice) {
    case SERVICE_ELECTRICITY:
        electricity_service(bill);
        break;
    case SERVICE_GAS:
        gas_service(bill);
        break;
    case SERVICE_WATER:
        water_service(bill);
        break;
    case SERVICE_PHONE:
        phone_service(bill);
        break;
    case SERVICE_INTERNET:
        internet_service(bill);
        break;
    case SERVICE_RENT:
        rent_service(bill);
        break;
    case SERVICE_WASTE:
        waste_service(bill);
        break;
    case SERVICE_DIGITAL:
        digital_service(bill);
        break;
    default:
        break;
    }
}

/* keep asking until the user chooses to continue without exporting */
static void offer_export(const Bill *bill)
{
    int choice;
    while ((choice = menu_export()) != 0) {
        if (choice == 1) {
            export_bill_pdf(bill);
        } else {
            export_bill_png(bill);
        }
    }
}

static void issue_new_bill(void)
{
    Bill bill;
    int selected[NB_SERVICES] = {0};
    int choice;
    int lines_before;

    bill_init(&bill);
    ui_style(UI_TITLE);
    printf("\n=============== NEW BILL ===============\n");
    ui_reset();
    read_customer_info(&bill);

    while (1) {
        choice = menu_services(selected);

        if (choice == MENU_FINISH) {
            if (bill.line_count == 0) {
                ui_warning("\n  Please add at least one service first.\n");
                continue;
            }
            break;
        }
        if (choice == MENU_CANCEL) {
            if (read_yes_no("  Cancel this bill? (y/n): ")) {
                bill_free(&bill);
                ui_warning("  Bill cancelled.\n");
                return;
            }
            continue;
        }
        if (selected[choice - 1]) {
            ui_warning("\n  This service is already in the bill.\n");
            continue;
        }

        lines_before = bill.line_count;
        run_service(choice, &bill);
        if (bill.line_count > lines_before) {
            selected[choice - 1] = 1;
        }
    }

    bill_display(&bill);
    if (history_save(&bill)) {
        ui_success("\n  The bill was recorded in the history (%s).\n",
                   HISTORY_FILE);
    }
    offer_export(&bill);
    bill_free(&bill);
}

/* floating point comparison with a small tolerance for two decimals */
static int almost_equal(double a, double b)
{
    double diff = a - b;

    return diff > -0.005 && diff < 0.005;
}

static void run_annex_b_test(void)
{
    Bill bill;

    bill_init(&bill);
    bill_load_annex_b(&bill);
    bill_display(&bill);
    printf("\nExpected totals (Annex B): %.2f / %.2f / %.2f DA\n",
           ANNEX_B_BEFORE_TAX, ANNEX_B_VAT, ANNEX_B_WITH_TAX);
    /* if all totals match the expected values the check is succesful */
    if (almost_equal(bill.total_before_tax, ANNEX_B_BEFORE_TAX)
        && almost_equal(bill.total_vat, ANNEX_B_VAT)
        && almost_equal(bill.total_with_tax, ANNEX_B_WITH_TAX)) {
        ui_success("Annex B check: PASS (computed totals match the expected values).\n");
    } else {
        ui_error("Annex B check: FAIL (computed totals differ from the expected values).\n");
    }
    offer_export(&bill);
    bill_free(&bill);
}

int main(void)
{
    int choice;

    ui_init();
    ui_style(UI_TITLE);
    printf("Welcome to Factureunique, the unified utility bill generator\n");
    ui_reset();

    while ((choice = menu_main()) != 0) {
        switch (choice) {
        case 1:
            issue_new_bill();
            break;
        case 2:
            history_show();
            break;
        case 3:
            run_annex_b_test();
            break;
        default:
            break;
        }
    }

    ui_style(UI_SUCCESS);
    printf("\nThank you for using Factureunique. Goodbye!\n");
    ui_reset();
    return 0;
}
