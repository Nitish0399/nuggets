import { useState, type SubmitEvent } from "react";
import { BrandLink } from "./components/BrandLink";
import { footerGroups, instagramUrl } from "./footer-content";

const year = new Date().getFullYear();

export function Footer() {
  const [status, setStatus] = useState<"idle" | "sending" | "success" | "error">("idle");

  async function requestEmailUpdates(event: SubmitEvent<HTMLFormElement>) {
    event.preventDefault();
    if (status === "sending") return;

    const form = event.currentTarget;
    const email = String(new FormData(form).get("email") ?? "").trim();
    if (!email) return;

    setStatus("sending");
    try {
      const response = await fetch("/v1/leads", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ email }),
        signal: AbortSignal.timeout(12000),
      });
      if (!response.ok) throw new Error("Signup failed");
      const result = await response.json();
      if (result.error !== null) throw new Error("Signup failed");
      form.reset();
      setStatus("success");
    } catch {
      setStatus("error");
    }
  }

  return (
    <footer className="site-footer">
      <div className="footer-panel">
        <BrandLink footer />
        <p className="footer-tagline">Little robots. Big personalities.</p>
        <div className="footer-grid">
          {footerGroups.map(({ title, links }) => (
            <nav key={title} aria-label={title}>
              <h2>{title}</h2>
              <ul>
                {links.map(([label, href]) => (
                  <li key={label}>
                    <a href={href}>{label}</a>
                  </li>
                ))}
              </ul>
            </nav>
          ))}
          <section aria-labelledby="stay-connected">
            <h2 id="stay-connected">Stay Connected</h2>
            <p>Be the first to meet our next little companion.</p>
            <form
              method="post"
              onSubmit={requestEmailUpdates}
              className="footer-signup"
            >
              <label htmlFor="footer-email" className="sr-only">
                Your email address
              </label>
              <input
                id="footer-email"
                name="email"
                type="email"
                autoComplete="email"
                placeholder="Your email address"
                required
                maxLength={254}
                disabled={status === "sending"}
              />
              <button type="submit" aria-label="Request product updates" disabled={status === "sending"}>
                →
              </button>
            </form>
            <p className="footer-signup-status" role="status">
              {status === "sending" && "Saving your signup…"}
              {status === "success" && "Thanks! You’re on the list for Nuggets updates."}
              {status === "error" && "We couldn’t save your signup. Please try again."}
            </p>
            <ul className="footer-socials" aria-label="Social media">
              <li>
                <a href={instagramUrl} className="inline-flex items-center gap-2">
                  <svg aria-hidden="true" width="19" height="19" viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8">
                    <rect x="3" y="3" width="18" height="18" rx="5" />
                    <circle cx="12" cy="12" r="4" />
                    <circle cx="17.5" cy="6.7" r="1" fill="currentColor" stroke="none" />
                  </svg>
                  Instagram
                </a>
              </li>
            </ul>
          </section>
        </div>
        <div className="footer-bottom">
          <p className="footer-copyright">
            © {year} Nuggets. All rights reserved.
          </p>
          <p>Designed with love in India. 🇮🇳</p>
        </div>
      </div>
    </footer>
  );
}
