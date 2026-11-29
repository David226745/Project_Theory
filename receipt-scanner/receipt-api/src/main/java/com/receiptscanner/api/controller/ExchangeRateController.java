package com.receiptscanner.api.controller;

import com.receiptscanner.api.model.ExchangeRate;
import com.receiptscanner.api.repository.ExchangeRateRepository;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import java.time.LocalDate;
import java.time.LocalDateTime;
import java.util.List;
import java.util.Locale;
import java.util.Map;

/**
 * CRUD endpoints for {@code /rates}, the exchange-rate cache used by the
 * console app. {@code GET /rates?base=USD&target=EUR&date=2025-03-14} looks
 * up one cached rate; POSTing a rate that already exists for the same pair
 * and date replaces it.
 */
@RestController
@RequestMapping("/rates")
public class ExchangeRateController extends AbstractCrudController<ExchangeRate> {

    private final ExchangeRateRepository rates;

    /**
     * Creates the controller.
     *
     * @param rates rate repository
     */
    public ExchangeRateController(ExchangeRateRepository rates) {
        super(rates, "Exchange rate");
        this.rates = rates;
    }

    /** {@inheritDoc} */
    @Override
    protected long deleteOlderThan(LocalDate date) {
        return rates.deleteByDateBefore(date);
    }

    /**
     * Supports the filters {@code base} + {@code target} and optionally {@code date}.
     *
     * @param filters query parameters
     * @return matching rates
     */
    @Override
    protected List<ExchangeRate> findAll(Map<String, String> filters) {
        String base = filters.get("base");
        String target = filters.get("target");
        if (base == null || target == null) {
            return rates.findAll();
        }
        base = base.toUpperCase(Locale.ROOT);
        target = target.toUpperCase(Locale.ROOT);
        String date = filters.get("date");
        if (date == null) {
            return rates.findByBaseAndTarget(base, target);
        }
        return rates.findByBaseAndTargetAndDate(base, target, LocalDate.parse(date)).map(List::of).orElse(List.of());
    }

    /**
     * Reuses the id of an existing rate for the same pair and date (upsert)
     * and fills in the retrieval time if missing.
     *
     * @param body the new rate
     * @return the rate to save
     */
    @Override
    protected ExchangeRate prepareForCreate(ExchangeRate body) {
        rates.findByBaseAndTargetAndDate(body.getBase(), body.getTarget(), body.getDate())
                .ifPresent(existing -> body.setId(existing.getId()));
        if (body.getRetrievalDate() == null) {
            body.setRetrievalDate(LocalDateTime.now());
        }
        return body;
    }
}
