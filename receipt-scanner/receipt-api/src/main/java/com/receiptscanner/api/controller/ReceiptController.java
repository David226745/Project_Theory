package com.receiptscanner.api.controller;

import com.receiptscanner.api.model.Receipt;
import com.receiptscanner.api.repository.ReceiptRepository;
import org.springframework.web.bind.annotation.RequestMapping;
import org.springframework.web.bind.annotation.RestController;

import java.time.LocalDate;

/**
 * CRUD endpoints for {@code /receipts}.
 */
@RestController
@RequestMapping("/receipts")
public class ReceiptController extends AbstractCrudController<Receipt> {

    private final ReceiptRepository receipts;

    /**
     * Creates the controller.
     *
     * @param receipts receipt repository
     */
    public ReceiptController(ReceiptRepository receipts) {
        super(receipts, "Receipt");
        this.receipts = receipts;
    }

    /** {@inheritDoc} */
    @Override
    protected long deleteOlderThan(LocalDate date) {
        return receipts.deleteByPurchaseDateBefore(date);
    }
}
