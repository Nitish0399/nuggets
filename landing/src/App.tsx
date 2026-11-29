import { BrandLink } from './components/BrandLink'
import buboConcept from './assets/bubo-concept.png'
import { Footer } from './Footer'
import { informationPages, supportUrl } from './footer-content'
import { policies } from './policies'
import { checkoutUrl, contactEmail, contactHref, preorderPrice, regularPrice } from './store'

const benefits = [
  ['A little company at your desk', 'Expressive eyes and playful movements give Bubo a personality of its own, from the start of your workday to the end of it.'],
  ['Say what’s on your mind', 'Start a conversation by saying “Hey Bubo.” Ask a question or talk through an idea while keeping your hands free.'],
  ['Make it feel like yours', 'Bubo can remember simple preferences you share, so future conversations can pick up on what you like.'],
]

const features = [
  ['Voice activation', 'On-device detection of “Hey Bubo” starts a voice interaction.'],
  ['Animated face', 'An expressive display gives Bubo a range of moods, from curious to sleepy.'],
  ['Self-balancing drive', 'Two wheels are designed to let Bubo roll, turn, and spin.'],
  ['Motorized ears', 'Bubo’s ears are designed to wiggle as part of its reactions.'],
]

const buttonClass = 'inline-flex items-center justify-center gap-2 rounded-full bg-ink px-6 py-3.5 text-sm font-bold text-cream transition hover:bg-ink/85 focus-visible:outline-2 focus-visible:outline-offset-4 focus-visible:outline-ink'

function Price() {
  return (
    <p className="flex flex-wrap items-baseline gap-x-3 gap-y-1">
      <span className="font-display text-4xl font-semibold tracking-tight">{preorderPrice}</span>
      <span className="text-lg text-ink-muted"><span className="sr-only">Regular price </span><s>{regularPrice}</s></span>
      <span className="text-xs font-semibold uppercase tracking-wider text-ink-muted">USD pre-order</span>
    </p>
  )
}

function Nav() {
  return (
    <header className="store-header sticky top-0 z-10 backdrop-blur-md">
      <div className="mx-auto flex max-w-6xl items-center justify-between gap-4 px-5 py-4 md:px-8">
        <BrandLink />
        <nav aria-label="Product" className="hidden items-center gap-8 text-sm font-semibold sm:flex">
          <a href="/#benefits" className="nav-link">Benefits</a>
          <a href="/#features" className="nav-link">Features</a>
        </nav>
        <a href="/#preorder" className={`${buttonClass} store-header-cta`}>Pre-order Bubo</a>
      </div>
    </header>
  )
}

function Hero() {
  return (
    <section id="bubo" className="store-hero scroll-mt-24">
      <div className="store-hero-inner mx-auto grid max-w-6xl items-center gap-10 px-5 md:grid-cols-2 md:px-8 lg:gap-18">
        <div>
          <h1 className="hero-title font-display leading-none font-medium tracking-tight">Meet Bubo.</h1>
          <p className="hero-subtitle mt-5 font-display text-2xl font-medium sm:text-3xl">Your Mini AI Robot Companion.</p>
          <p className="mt-4 max-w-md leading-relaxed text-ink-muted">
            A small, expressive robot you can talk to, with glowing eyes, wiggly ears, and a habit of making ordinary moments a little more playful.
          </p>
          <div className="mt-8"><Price /></div>
          <div className="mt-6 flex flex-wrap items-center gap-5">
            <a href="#preorder" className={`${buttonClass} hero-cta`}>Pre-order Bubo <span aria-hidden="true">→</span></a>
            <a href="#features" className="text-sm font-semibold underline underline-offset-4">Explore features</a>
          </div>
        </div>
        <figure className="hero-figure">
          <div className="relative mx-auto aspect-[275/385] w-full max-w-[360px] overflow-hidden rounded-[1.6rem] bg-lavender-soft">
            <img
              src={buboConcept}
              alt="Bubo concept with lavender bunny ears, a smiling black display, and two wheels"
              className="absolute top-0 left-[-45.45%] w-[290.91%] max-w-none"
              fetchPriority="high"
            />
          </div>
          <figcaption className="mt-3 text-center text-sm text-ink-muted">Bubo concept render</figcaption>
        </figure>
      </div>
    </section>
  )
}

function ProductDetails() {
  return (
    <>
      <section id="benefits" className="benefits-section scroll-mt-24 px-5 py-16 md:px-8 md:py-24">
        <div className="mx-auto max-w-6xl">
          <h2 className="font-display text-4xl font-semibold tracking-tight">What Bubo brings to your desk</h2>
          <div className="mt-8 grid gap-4 md:grid-cols-3">
            {benefits.map(([title, copy]) => (
              <article key={title} className="benefit-card rounded-3xl p-7">
                <h3 className="font-display text-xl font-semibold">{title}</h3>
                <p className="mt-3 leading-relaxed text-ink-muted">{copy}</p>
              </article>
            ))}
          </div>
        </div>
      </section>
      <section id="features" className="mx-auto max-w-6xl scroll-mt-24 px-5 py-16 md:px-8 md:py-20">
        <h2 className="font-display text-4xl font-semibold tracking-tight">Bubo’s features</h2>
        <p className="mt-3 text-ink-muted">Bubo is in development. Features describe the current design.</p>
        <dl className="mt-8 grid gap-x-12 sm:grid-cols-2">
          {features.map(([title, copy]) => (
            <div key={title} className="border-t border-ink/12 py-5">
              <dt className="font-display text-xl font-semibold">{title}</dt>
              <dd className="mt-2 leading-relaxed text-ink-muted">{copy}</dd>
            </div>
          ))}
        </dl>
      </section>
    </>
  )
}

function Preorder() {
  return (
    <section id="preorder" className="mx-auto max-w-6xl scroll-mt-24 px-5 pb-16 md:px-8">
      <div className="grid items-center gap-8 order-panel rounded-[2rem] p-7 sm:p-10 md:grid-cols-2 md:p-12">
        <div>
          <h2 className="font-display text-4xl font-semibold tracking-tight">Pre-order Bubo</h2>
          <p className="mt-3 max-w-sm leading-relaxed text-ink-muted">Pre-order one Bubo at the introductory price.</p>
          <div className="mt-5"><Price /></div>
        </div>
        <div className="rounded-3xl bg-white p-6 sm:p-8">
          {checkoutUrl ? (
            <a href={checkoutUrl} className={buttonClass}>Continue to checkout <span aria-hidden="true">→</span></a>
          ) : (
            <button type="button" disabled className="rounded-full bg-cream-dark px-6 py-3.5 text-sm font-bold text-ink-muted">
              Checkout opens soon
            </button>
          )}
          <p className="mt-4 text-sm leading-relaxed text-ink-muted">
            Review <a className="underline underline-offset-3" href="/shipping">shipping</a>,{' '}
            <a className="underline underline-offset-3" href="/returns">returns</a>, and{' '}
            <a className="underline underline-offset-3" href="/terms">terms</a> before placing your pre-order.
          </p>
        </div>
      </div>
    </section>
  )
}

const path = window.location.pathname.replace(/\/+$/, '') || '/'
const policy = [...policies, ...informationPages].find((entry) => entry.path === path)

document.title = path === '/' ? 'Bubo by Nuggets | Mini AI Robot Companion' : `${policy?.title ?? 'Page not found'} | Nuggets`

export default function App() {
  return (
    <div className="min-h-svh">
      <Nav />
      <main>
        {policy ? (
          <article className="mx-auto max-w-3xl px-5 py-16 md:px-8 md:py-20">
            <a href="/" className="text-sm font-semibold underline underline-offset-4">← Back to Bubo</a>
            <h1 className="mt-5 font-display text-5xl font-semibold tracking-tight">{policy.title}</h1>
            {!checkoutUrl && policies.some((entry) => entry.path === path) && <p className="mt-5 rounded-xl bg-lavender-soft px-4 py-3 text-sm text-ink-muted">Draft for pre-order launch.</p>}
            <div className="mt-10 space-y-7">
              {policy.sections.map(([title, copy]) => (
                <section key={title}>
                  <h2 className="font-display text-2xl font-semibold">{title}</h2>
                  <p className="mt-2 leading-relaxed text-ink-muted">{copy}</p>
                </section>
              ))}
              {'contact' in policy && (
                <section>
                  <h2 className="font-display text-2xl font-semibold">Get in touch</h2>
                  <p className="mt-2 leading-relaxed text-ink-muted">
                    {policy.contact}{' '}<a href={contactHref} className="font-semibold underline underline-offset-4">{contactEmail}</a>.
                  </p>
                  {path === '/contact' && supportUrl && (
                    <p className="mt-2"><a href={supportUrl} className="font-semibold underline underline-offset-4">Visit online support</a></p>
                  )}
                </section>
              )}
            </div>
          </article>
        ) : path === '/' ? (
          <>
            <Hero />
            <ProductDetails />
            <Preorder />
          </>
        ) : (
          <section className="mx-auto max-w-3xl px-5 py-20">
            <h1 className="font-display text-4xl font-semibold">Page not found</h1>
            <a href="/" className="mt-5 inline-block underline underline-offset-4">Back to Bubo</a>
          </section>
        )}
      </main>
      <Footer />
    </div>
  )
}
