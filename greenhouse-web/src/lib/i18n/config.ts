export const i18nConfig = {
  locales: ['ru', 'en'],
  defaultLocale: 'ru',
  localeDetection: true,
};

export type Locale = (typeof i18nConfig.locales)[number];

export function isValidLocale(locale: string): locale is Locale {
  return i18nConfig.locales.includes(locale as Locale);
}