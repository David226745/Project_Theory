package com.receiptscanner.api;

import org.springframework.boot.SpringApplication;
import org.springframework.boot.autoconfigure.SpringBootApplication;

/**
 * Spring Boot entry point of the REST API that stores receipts and cached
 * exchange rates in MongoDB.
 */
@SpringBootApplication
public class ReceiptApiApplication {

    /**
     * Starts the API server.
     *
     * @param args command-line arguments
     */
    public static void main(String[] args) {
        SpringApplication.run(ReceiptApiApplication.class, args);
    }
}
