"""PlatformIO custom target: sync the zh-cn branch with upstream and push it to both remotes.

PROJECT TASKS > <env> > Custom > Git Sync runs the same steps as the local `git sync` alias:
switch to zh-cn, rebase it onto the latest origin/main (autostashing local changes) and push it to
the GitHub fork and the Gitea server.
"""
Import("env")

env.AddCustomTarget(
    name="git_sync",
    dependencies=None,
    actions=[
        "git switch zh-cn && git pull --rebase --autostash origin main && "
        "git push --force-with-lease github zh-cn && git push --force-with-lease gitea zh-cn"
    ],
    title="Git Sync",
    description="Sync zh-cn with upstream main and push to GitHub and Gitea",
    always_build=True,
)
