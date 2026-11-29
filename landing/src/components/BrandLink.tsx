import logo from '../assets/logo.png'

export function BrandLink({ footer = false }: { footer?: boolean }) {
  return (
    <a href="/" className={footer ? 'wordmark footer-wordmark' : 'wordmark'}>
      <span className="wordmark-symbol" aria-hidden="true">
        <img src={logo} alt="" width={500} height={500} />
      </span>
      <span>nuggets.</span>
    </a>
  )
}
