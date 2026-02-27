# Balveda Git Setup + Push (same flow as Horza)

`horza` uses:
- branch: `main`
- remote: `origin`
- remote URL format: `https://github.com/mehmedthe2nd/<repo>.git`

Use the same pattern for `balveda`.

## 1) First-time setup

```bash
cd /home/mehmed-ii/balveda

git init
git branch -M main
git remote add origin https://github.com/mehmedthe2nd/balveda.git
```

If `origin` already exists:

```bash
git remote set-url origin https://github.com/mehmedthe2nd/balveda.git
```

## 2) Commit and push

```bash
cd /home/mehmed-ii/balveda

git add .
git commit -m "initial: balveda setup"
git push -u origin main
```

## 3) Normal update flow

```bash
cd /home/mehmed-ii/balveda

git add .
git commit -m "your message"
git push
```

## 4) Quick verification

```bash
cd /home/mehmed-ii/balveda

git status --short --branch
git remote -v
```
