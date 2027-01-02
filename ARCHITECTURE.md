# Bloody Browser

## C1 · System context

```mermaid
flowchart TD
  U["User"] -->|enters URL or query| B["Bloody Browser"]
  B -->|loads pages| W["Websites"]
  B -->|sends queries| S["Search provider"]
  S -->|returns result links| B
```

## C2 · Containers

```mermaid
flowchart TD
  A["Native Blood app"] -->|saves bookmarks and settings| P[("Local JSON profile")]
  A -->|passes approved URLs| E["System web engine"]
  E -->|fetches pages| W["Websites"]
  E -->|manages| S[("Cookies and cache")]
```
