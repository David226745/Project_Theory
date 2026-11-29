package com.receiptscanner.api.repository;

import com.receiptscanner.api.model.Receipt;
import org.springframework.data.mongodb.repository.MongoRepository;

import java.time.LocalDate;

/**
 * MongoDB repository for receipts.
 */
public interface ReceiptRepository extends MongoRepository<Receipt, String> {

    /**
     * Deletes receipts purchased before a date.
     *
     * @param date exclusive upper bound
     * @return number of deleted receipts
     */
    long deleteByPurchaseDateBefore(LocalDate date);
}
