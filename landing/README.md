# React + TypeScript + Vite

This template provides a minimal setup to get React working in Vite with HMR and some Oxlint rules.

Currently, two official plugins are available:

- [@vitejs/plugin-react](https://github.com/vitejs/vite-plugin-react/blob/main/packages/plugin-react) uses [Oxc](https://oxc.rs)
- [@vitejs/plugin-react-swc](https://github.com/vitejs/vite-plugin-react/blob/main/packages/plugin-react-swc) uses [SWC](https://swc.rs/)

## React Compiler

The React Compiler is not enabled on this template because of its impact on dev & build performances. To add it, see [this documentation](https://react.dev/learn/react-compiler/installation).

## Expanding the Oxlint configuration

If you are developing a production application, we recommend enabling type-aware lint rules by installing `oxlint-tsgolint` and editing `.oxlintrc.json`:

```json
{
  "$schema": "./node_modules/oxlint/configuration_schema.json",
  "plugins": ["react", "typescript", "oxc"],
  "options": {
    "typeAware": true
  },
  "rules": {
    "react/rules-of-hooks": "error",
    "react/only-export-components": ["warn", { "allowConstantExport": true }]
  }
}
```

See the [Oxlint rules documentation](https://oxc.rs/docs/guide/usage/linter/rules) for the full list of rules and categories.

## Bubo pre-orders

The storefront uses Stripe-hosted checkout. Configure a one-time Bubo payment
link for $249 USD with shipping address collection, supported destinations,
applicable shipping rates and taxes, and order confirmation. Set its
`https://buy.stripe.com/…` URL as `VITE_BUBO_CHECKOUT_URL` in `.env.local` for
development or as a build environment variable for deployment. Restart Vite or
rebuild after changing the value. A missing or invalid link keeps checkout closed.

Finalize the shipping window, returns, refunds, seller and support details, and
privacy disclosures before configuring a live link. Have the production host
serve `index.html` for the four policy paths so direct visits work.

## Footer destinations

For a static host, serve `index.html` for the footer's informational and
policy routes. Set these optional build variables when the destinations are
ready:

- `VITE_NUGGETS_APP_URL` and `VITE_NUGGETS_SUPPORT_URL` for the app and general support.
Use HTTPS destinations.

The footer newsletter posts to Nexus at `/v1/leads`. Start Nexus on port 8080
for local development, or set `NEXUS_PROXY_TARGET` before starting Vite.
In production, route `POST /v1/leads` on the storefront origin to Nexus
before the storefront's HTML fallback.
