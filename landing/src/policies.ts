import { preorderPrice } from './store'

export const policies = [
  {
    path: '/shipping',
    title: 'Shipping',
    contact: 'For delivery questions or address changes, include your order number when you email',
    sections: [
      ['Shipping destinations', 'Check the available destinations and shipping costs before paying. Shipping regions and rates are pending confirmation.'],
      ['Dispatch timing', 'The Bubo dispatch window is pending confirmation. Once orders open, review the estimated dispatch window before placing your pre-order.'],
      ['Order updates', 'Keep your order confirmation so you can use its order number when asking about delivery or requesting an address change.'],
    ],
  },
  {
    path: '/returns',
    title: 'Returns & refunds',
    contact: 'For cancellations, returns, or refund requests, include your order number when you email',
    sections: [
      ['Cancelling a pre-order', 'Keep your order confirmation handy when requesting a cancellation.'],
      ['Returns after delivery', 'The return window, eligibility conditions, and return instructions are pending confirmation. If your order arrives damaged or incorrect, keep the packaging and contact us using the email below.'],
    ],
  },
  {
    path: '/privacy',
    title: 'Privacy policy',
    contact: 'For privacy questions or requests about your personal information, email',
    sections: [
      ['Storefront and checkout', 'When you sign up for product updates, Nuggets stores your email address and uses it to send those updates. To stop receiving updates or request removal, email us using the contact address below. When checkout is available, Stripe collects payment, contact, and delivery details to process the purchase. The store uses order details to fulfil the order and respond to support requests.'],
      ['Bubo voice features', 'The current voice prototype listens for its wake phrase on the device. When activated, recorded speech can be sent to the voice service and processed by transcription and AI providers. The current backend keeps recent text exchanges for up to 15 minutes after the last completed turn.'],
      ['Saved preferences', 'Bubo’s current voice service can remember short preferences shared by people speaking to the device. Those saved facts are shared on that device. Its owner can review, edit, or delete them.'],
    ],
  },
  {
    path: '/terms',
    title: 'Terms & conditions',
    contact: 'For questions about these terms, email',
    sections: [
      ['Pre-order price', `The advertised price for one Bubo pre-order is ${preorderPrice} USD. Review the final total, including applicable shipping and taxes, before paying.`],
      ['Product development', 'Bubo is in development. Product imagery depicts a concept, and final hardware and software specifications may change.'],
      ['Order confirmation', 'A pre-order is completed through hosted checkout. Keep the resulting order confirmation for your records and refer to the shipping and returns pages before ordering.'],
    ],
  },
] as const
