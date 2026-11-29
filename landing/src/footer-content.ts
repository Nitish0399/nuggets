function httpsUrl(value: string | undefined) {
  try {
    const url = new URL(value ?? '')
    return url.protocol === 'https:' ? url.href : undefined
  } catch {
    return undefined
  }
}

export const supportUrl = httpsUrl(import.meta.env.VITE_NUGGETS_SUPPORT_URL)
const appUrl = httpsUrl(import.meta.env.VITE_NUGGETS_APP_URL)

export const instagramUrl = 'https://www.instagram.com/meet_nuggets'

export const footerGroups = [
  {
    title: 'Explore',
    links: [['Meet Bubo', '/#bubo'], ['Our Robots', '/#bubo'], ['Nuggets App', appUrl ?? '/app']],
  },
  {
    title: 'Support',
    links: [
      ['Help Center', '/help'],
      ['Track Your Order', '/track-order'],
      ['Shipping & Delivery', '/shipping'],
      ['Returns & Refunds', '/returns'],
      ['Warranty', '/warranty'],
      ['Contact Us', '/contact'],
    ],
  },
  {
    title: 'Company',
    links: [['About Us', '/about'], ['Our Story', '/our-story'], ['Careers', '/careers'], ['Partner With Us', '/partners']],
  },
] as const

export const legalLinks = [
  ['Privacy Policy', '/privacy'],
  ['Terms & Conditions', '/terms'],
  ['Product Safety', '/product-safety'],
  ['Cookie Policy', '/cookies'],
] as const

export const informationPages = [
  { path: '/app', title: 'Nuggets App', sections: [['Availability', 'App availability and setup details will be shared closer to launch.']] },
  { path: '/help', title: 'Help Center', contact: 'For pre-order or product questions, email', sections: [
    ['Pre-orders and delivery', 'Review the shipping and returns pages for current pre-order information.'],
  ] },
  { path: '/track-order', title: 'Track Your Order', contact: 'For help tracking your shipment, include your order number when you email', sections: [['Find your tracking details', 'Check your dispatch email for the carrier and tracking link.']] },
  { path: '/warranty', title: 'Warranty', contact: 'For warranty questions, email', sections: [['Coverage', 'Warranty coverage and the claims process are pending confirmation. Keep your order confirmation for your records.']] },
  { path: '/contact', title: 'Contact Us', contact: 'For general enquiries, product questions, or order support, email', sections: [['Order support', 'If you’re writing about an existing order, include your order number.']] },
  { path: '/about', title: 'About Us', sections: [['Nuggets', 'Nuggets makes little robots with big personalities. Bubo is our first Mini AI Robot Companion.']] },
  { path: '/our-story', title: 'Our Story', sections: [['It starts with Bubo', 'Bubo brings together an expressive face, playful movement, and voice interaction in a Mini AI Robot Companion designed to live on your desk.']] },
  { path: '/careers', title: 'Careers', sections: [['Open roles', 'There are currently no roles listed here.']] },
  { path: '/partners', title: 'Partner With Us', contact: 'For partnership enquiries, email', sections: [['Partnerships', 'Tell us a little about your organisation and how you’d like to work with Nuggets.']] },
  { path: '/product-safety', title: 'Product Safety', contact: 'To report a product safety concern, email', sections: [['Bubo in development', 'Operating instructions and product safety information will accompany the final hardware.']] },
  { path: '/cookies', title: 'Cookie Policy', contact: 'For questions about cookies, email', sections: [['This storefront', 'This storefront does not set its own cookies. Hosted checkout and other external services may set their own cookies under their respective policies.']] },
] as const
