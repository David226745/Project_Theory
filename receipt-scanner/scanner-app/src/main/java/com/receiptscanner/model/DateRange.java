package com.receiptscanner.model;

import com.receiptscanner.exception.ValidationException;

import java.time.LocalDate;

/**
 * An inclusive range of dates used to filter reports.
 *
 * @param start first day (inclusive)
 * @param end   last day (inclusive)
 */
public record DateRange(LocalDate start, LocalDate end) {

    /**
     * Validates that both bounds are present and ordered.
     *
     * @throws IllegalArgumentException if invalid
     */
    public DateRange {
        if (start == null || end == null) {
            throw new IllegalArgumentException("Both start and end dates are required");
        }
        if (start.isAfter(end)) {
            throw new IllegalArgumentException("Start date " + start + " is after end date " + end);
        }
    }

    /**
     * Creates a validated range, translating errors into a checked exception.
     *
     * @param start first day
     * @param end   last day
     * @return the range
     * @throws ValidationException if the bounds are invalid
     */
    public static DateRange of(LocalDate start, LocalDate end) throws ValidationException {
        try {
            return new DateRange(start, end);
        } catch (IllegalArgumentException e) {
            throw new ValidationException(e.getMessage());
        }
    }

    /**
     * Checks whether a date falls inside the range.
     *
     * @param date the date to test
     * @return {@code true} if {@code start <= date <= end}
     */
    public boolean contains(LocalDate date) {
        return date != null && !date.isBefore(start) && !date.isAfter(end);
    }

    @Override
    public String toString() {
        return start + " .. " + end;
    }
}
