# Configuration file for the Sphinx documentation builder.
#
# E-Planner -- documentation (installation, utilisation, API).
# See https://www.sphinx-doc.org/en/master/usage/configuration.html

# -- Project information -----------------------------------------------------

project = 'E-Planner'
copyright = '2026, Halim Djerroud'
author = 'Halim Djerroud'
release = '0.0.1'

# -- General configuration ---------------------------------------------------

extensions = [
    'sphinx_design',               # onglets, badges, cartes
    'sphinx_copybutton',           # bouton copier sur les blocs de code
    'sphinx_togglebutton',         # blocs repliables
    'sphinx_last_updated_by_git',  # date de mise a jour de chaque page
    'notfound.extension',          # vraie page 404, avec menu et recherche
]

templates_path = ['_templates']
exclude_patterns = []

language = 'fr'

# API C++ : decrite avec le domaine C++ de Sphinx (.. cpp:class::, ...).
primary_domain = 'cpp'
highlight_language = 'cpp'
cpp_index_common_prefix = ['eplanner::']

# -- Options for HTML output -------------------------------------------------

html_theme = 'sphinx_rtd_theme'
html_static_path = ['_static']
html_css_files = ['eplanner.css']
html_title = 'E-Planner'

# -- Extensions ---------------------------------------------------------------

# Bouton copier : on retire l'invite de commande, pour que la commande copiee
# se colle telle quelle dans un terminal.
copybutton_prompt_text = r"\$ |>>> "
copybutton_prompt_is_regexp = True
copybutton_only_copy_prompt_lines = False

# Date de derniere modification, tiree de git, en pied de page.
html_last_updated_fmt = '%d/%m/%Y'

# Le site est servi a la racine du domaine.
notfound_urls_prefix = '/'
