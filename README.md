# Dimensional Weight Check

Audit the **billable weight**, not the price, on a batch of shipment records. Give the tool a worksheet of service rules and a shipment export with the invoiced weights. Each result identifies the rounded dimensions, the controlling weight, the estimate, and whether the invoice landed above or below it. It never calls a carrier API or modifies input files.

## Try it

```sh
c++ -std=c++17 -O2 -Wall -Wextra -Wpedantic audit.cpp -o /tmp/dimensional-weight-check
/tmp/dimensional-weight-check examples/rules.csv examples/shipments.csv
python3 tests/check.py /tmp/dimensional-weight-check
```

The demo uses fictional services. `BOX-B` matches at 1,500 g. `BOX-C` is billed 100 g above its 300 g model minimum. `BOX-D` is billed 100 g below its 1,800 g estimate. A discrepancy is a review item, not proof that the carrier invoice is wrong.

## Inputs and calculation

Use the exact headers in the two examples. Accepts LF or CRLF, simple comma-separated fields without quoting, spaces, blank lines, or a byte-order mark. IDs can contain ASCII letters, digits, periods, underscores, and hyphens but cannot start with a hyphen. Both service and shipment IDs are unique in their respective tables. Dimensions are integer millimetres; weights are integer grams.

1. Round each outside dimension up to the service's `dimension_step_mm`.
2. Multiply rounded dimensions and divide by `divisor_cm3_per_kg`. The volume in mm³ divided by this divisor directly gives grams: converting volume to cm³ and weight to grams cancel one another. Round this fraction up to a gram.
3. Take the maximum of actual, dimensional, and minimum billable weight; list all ties.
4. Round up to `bill_step_g`. Compare the observed invoiced grams against this estimate.

All rounding is exact integer arithmetic. Dimensions must be 1–100,000 mm; dimension steps 1–10,000 mm; divisors 1–100,000 cm³/kg; bill steps 1–1,000,000 g. Actual weight must be positive; actual, observed and minimum weights are capped at 1,000,000,000 g. Unknown services, duplicate identifiers and malformed rows abort the entire audit before any report is emitted.

Exit status: `0` all match; `1` valid report with discrepancies; `2` invalid input or I/O failure.

This model handles per-parcel ceiling rules and a minimum. It does not model zone pricing, surcharges, carrier-specific rounding down/to-nearest, package grouping, eligibility thresholds, or negotiated rates. Use verified rule sheets rather than the sample service values.
