package com.receiptscanner.api.repository;

import com.receiptscanner.api.model.ExchangeRate;
import org.springframework.data.mongodb.repository.MongoRepository;

import java.time.LocalDate;
import java.util.List;
import java.util.Optional;

/**
 * MongoDB repository for cached exchange rates.
 */
public interface ExchangeRateRepository extends MongoRepository<ExchangeRate, String> {

    /**
     * Finds the rate for a pair on a date.
     *
     * @param base   base currency
     * @param target target currency
     * @param date   date
     * @return the rate, if cached
     */
    Optional<ExchangeRate> findByBaseAndTargetAndDate(String base, String target, LocalDate date);

    /**
     * Finds all cached rates for a pair.
     *
     * @param base   base currency
     * @param target target currency
     * @return rates
     */
    List<ExchangeRate> findByBaseAndTarget(String base, String target);

    /**
     * Deletes rates dated before a date.
     *
     * @param date exclusive upper bound
     * @return number of deleted rates
     */
    long deleteByDateBefore(LocalDate date);
}
