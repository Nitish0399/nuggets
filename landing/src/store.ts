export const contactEmail = 'contact@meetnuggets.com'
export const contactHref = `mailto:${contactEmail}`

export const preorderPrice = '$249'
export const regularPrice = '$499'

function getCheckoutUrl() {
  try {
    const url = new URL(import.meta.env.VITE_BUBO_CHECKOUT_URL ?? '')
    if (url.origin === 'https://buy.stripe.com' && /^\/[a-zA-Z0-9_]+$/.test(url.pathname)) {
      return url.href
    }
  } catch {
    // Checkout stays closed when a payment link has not been configured.
  }
}

export const checkoutUrl = getCheckoutUrl()
