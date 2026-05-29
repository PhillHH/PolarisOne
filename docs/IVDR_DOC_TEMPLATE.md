# EU Declaration of Conformity (DoC) — Template

**Regulation:** EU 2017/746 (IVDR) Annex IV.
**Status:** Template.

The EU DoC is the formal manufacturer declaration that the device meets
IVDR requirements. The template below is the canonical Phoenix
DoC layout. Manufacturer fills in fields per device variant + release.

---

```
EU DECLARATION OF CONFORMITY
per Regulation (EU) 2017/746 (IVDR), Annex IV

1. PRODUCT IDENTIFICATION

   Product name:            Phoenix IVD Reader
   Trade name (if any):     [____________________]
   Product code(s):         [____________________]
   Basic UDI-DI:            [____________________]
   Models / variants:       [____________________]
   Catalogue / reference:   [____________________]
   Software version:        [____________________]
   Hardware revision:       [____________________]

2. MANUFACTURER

   Name:        Polaris Diagnostics Europe GmbH
   Registered office:
                [street, postcode, city, country]
   SRN:         [____________________]
   Contact:     [phone, email]

3. AUTHORIZED REPRESENTATIVE (if applicable)

   Name:        Not applicable — manufacturer is EU-established.

4. THIS DECLARATION OF CONFORMITY IS ISSUED UNDER THE SOLE
   RESPONSIBILITY OF THE MANUFACTURER

5. OBJECT OF DECLARATION

   The above-listed device(s).

6. CONFORMITY STATEMENT

   The object of the declaration described above is in conformity with
   the relevant Union harmonisation legislation:
       Regulation (EU) 2017/746 of 5 April 2017
       on in vitro diagnostic medical devices (IVDR).

7. CLASSIFICATION

   Risk class:              [A / B / C / D] per Annex VIII of IVDR
   Rationale:               [reference to IVDR_RISK_FILE.md §3]

8. CONFORMITY ASSESSMENT PROCEDURE

   [For Class A: self-declaration, no Notified Body.
    For Class B / C / D: Annex IX (full quality assurance) or
    Annex X + XI (type examination + production quality assurance).]

   Notified Body name + number: [____________________]
   Certificate reference:        [____________________]
   Date of certificate:          [____________________]

9. APPLICABLE STANDARDS

   The following harmonised standards and common specifications were
   applied:
       - ISO 13485:2016     Medical devices — QMS
       - ISO 14971:2019     Risk management
       - IEC 60601-1:2005+A1:2012     Medical electrical equipment — General
       - IEC 60601-1-2:2014           EMC
       - IEC 62304:2006+A1:2015       Medical device software
       - IEC 62366-1:2015             Usability engineering
       - ISO 15223-1:2021             Symbols
       - IEC 81001-5-1:2021           Health software cybersecurity
       - ISO 20916:2019               Clinical performance studies
       - [other standards as applicable]

10. SIGNATURE

    Signed for and on behalf of:
        Polaris Diagnostics Europe GmbH
        [city, date]

    Name:        [____________________]
    Function:    [____________________]
    Signature:   [____________________]

This declaration is issued under the sole responsibility of the
manufacturer and shall be kept available for the competent authorities
for at least 10 years from the date the last device was placed on the
market.
```

---

## Versioning

Each release of Phoenix that triggers a new UDI-DI (per
`IVDR_UDI_EUDAMED_PLAN.md` §5) requires a new EU DoC. Records of all
issued DoCs are retained per `QMS_ISO_13485_SUMMARY.md` §7.

## Cross-References

- `IVDR_GSPR_CHECKLIST.md` — Annex I conformity evidence
- `IVDR_TECHNICAL_DOC_INDEX.md` — supporting technical documentation
- `IVDR_RISK_FILE.md` — classification rationale
- `IVDR_SOFTWARE_VALIDATION_PLAN.md` — software validation evidence
