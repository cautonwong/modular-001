# Products

Each product descriptor selects components and a platform. It contains no
business rules. Product code lives in the matching target directory.

Only products with a buildable target and an acceptance entry are listed. A
descriptor without a build is removed instead of kept as a plan.
`tools/check_components.py` checks that every listed component exists and that
component manifests are consistent.
